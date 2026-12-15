#include "store/internal.h"

static int bind_text(sqlite3_stmt *q, int i, const char *s) {
  return sqlite3_bind_text(q,i,s,-1,SQLITE_STATIC);
}

static int bind_bytes(sqlite3_stmt *q, int i, const Bytes *b) {
  return sqlite3_bind_blob(q,i,b->data,(int)b->n,SQLITE_STATIC);
}

static const char *column(sqlite3_stmt *q, int col, unsigned cap) {
  if (sqlite3_column_type(q,col) != SQLITE_TEXT) return NULL;
  const char *s = (const char *)sqlite3_column_text(q,col);
  int n = sqlite3_column_bytes(q,col);
  return s && n > 0 && (unsigned)n<=cap && !memchr(s,0,(size_t)n) ? s : NULL;
}

/* The cached graph is specific to a live binding. Its wire operands
   include slot numbers that the immutable identity deliberately erases.
   Renames need no change here. */
static void recipe_key(Item *s, const char *hash, char out[KEY_SIZE]) {
  Digest d;
  digest_init(&d,"vigil.s3.recipe");
  digest_text(&d,s->source);
  digest_text(&d,s->role);
  digest_text(&d,hash);
  digest_field(&d,s->recipe.data,s->recipe.n);
  digest_finish(&d,out);
}

static int valid_role(const char *s) {
  return s && (!strcmp(s,"value") || !strcmp(s,"test") ||
               !strcmp(s,"contract") || !strcmp(s,"proof"));
}

static int read_item(Plan *p, sqlite3_stmt *q) {
  if (sqlite3_column_type(q,0) != SQLITE_INTEGER ||
      sqlite3_column_type(q,5) != SQLITE_BLOB)
    return problem(p,NULL,"STORE_FORMAT","missing or malformed live definition");
  sqlite3_int64 raw = sqlite3_column_int64(q,0);
  const char *name = column(q,1,63), *hash = column(q,2,KEY_SIZE-1);
  const char *role = column(q,3,11), *source = column(q,4,STORE_SOURCE);
  const void *graph = sqlite3_column_blob(q,5);
  int n = sqlite3_column_bytes(q,5);
  const char *checksum = column(q,6,KEY_SIZE-1);
  if (raw != (sqlite3_int64)(p->count+1) || raw > MAX_DEFS ||
      !valid_name(name) || by_name(p,name) ||
      !hash || strlen(hash) != KEY_SIZE-1 || !valid_role(role) ||
      !source || !graph || n<=0 || n>MAX_IMAGE)
    return problem(p,NULL,"STORE_FORMAT","missing or malformed live definition");
  int slot = (int)raw;
  Item *s = p->items+slot;
  p->count = slot;
  s->slot = slot;
  s->was = 1;
  strcpy(s->old,hash);
  strcpy(s->role,role);
  strcpy(s->name,name);
  int len = snprintf(s->symbol,sizeof s->symbol,"g%d",slot);
  if (len<=0 || (size_t)len>=sizeof s->symbol) return problem(p,s,"IO","cannot format slot");
  s->source = arena_strndup(&p->k.arena,source,strlen(source));
  if (!s->source) return problem(p,s,"CHECK_MEMORY","no room for definition");
  if (!append_bytes(p,&s->recipe,graph,(size_t)n)) return 0;
  char key[KEY_SIZE];
  recipe_key(s,s->old,key);
  if (!checksum || strcmp(key,checksum))
    return problem(p,s,"STORE_CONTENT","saved graph does not match this binding");
  return 1;
}

int compare_item(Plan *p, Item *s, int old) {
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"SELECT signature,syntax,image,inferred,obligations "
               "FROM objects WHERE hash=?1",p->r)) return 0;
  int rc = bind_text(q,1,s->hash);
  if (rc == SQLITE_OK) rc = sqlite3_step(q);
  int ok = 0;
  if (rc == SQLITE_ROW) {
    const char *ty = column(q,0,MAX_IMAGE), *body = column(q,1,MAX_IMAGE);
    const void *image = sqlite3_column_type(q,2) == SQLITE_BLOB ? sqlite3_column_blob(q,2) : NULL;
    int bytes = image ? sqlite3_column_bytes(q,2) : -1;
    ok = ty && body && image && !strcmp(ty,s->signature) && !strcmp(body,s->syntax) &&
         bytes >= 0 && (unsigned)bytes == s->image.n && !memcmp(image,s->image.data,s->image.n) &&
         sqlite3_column_type(q,3) == SQLITE_INTEGER &&
         sqlite3_column_type(q,4) == SQLITE_INTEGER &&
         sqlite3_column_int64(q,3) == (sqlite3_int64)s->inferred &&
         sqlite3_column_int64(q,4) == (sqlite3_int64)s->obligations;
    if (ok) {
      rc = sqlite3_step(q);
      ok = rc == SQLITE_DONE;
    }
  }
  if (!ok && (rc == SQLITE_ROW || rc == SQLITE_DONE))
    problem(p,s,old ? "STORE_CONTENT" : "COLLISION","immutable content mismatch");
  return finish(p->db,q,ok,p->r);
}

int load_plan(Plan *p) {
  p->items = space(p,(MAX_DEFS+1)*sizeof *p->items);
  if (!p->items) return 0;
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"SELECT n.slot,n.name,n.hash,n.role,r.source,r.graph,r.checksum "
               "FROM names n LEFT JOIN recipes r ON n.slot=r.slot ORDER BY n.slot",p->r))
    return 0;
  int rc;
  while ((rc=sqlite3_step(q)) == SQLITE_ROW) if (!read_item(p,q)) break;
  if (!finish(p->db,q,rc == SQLITE_DONE,p->r)) return 0;
  if (!prepare(p->db,&q,"SELECT 1 FROM recipes r LEFT JOIN names n ON n.slot=r.slot "
               "WHERE n.slot IS NULL LIMIT 1",p->r)) return 0;
  rc = sqlite3_step(q);
  if (rc == SQLITE_ROW) problem(p,NULL,"STORE_FORMAT","orphaned recipe record");
  if (!finish(p->db,q,rc == SQLITE_DONE,p->r)) return 0;
  p->original = p->count;
  for (int i=1;i<=p->count;i++) {
    Item *s = p->items+i;
    DeclList list = {0};
    if (!parse_declarations(&p->k,"stored",s->source,strlen(s->source),&list))
      return diagnostic(p,s);
    if (list.count != 1 || strcmp(list.items[0].name,s->symbol))
      return problem(p,s,"STORE_FORMAT","wrong stored declaration");
    s->decl = list.items[0];
    if (!resolve_item(p,s) || !render_item(p,s,1) || !identify(p,s,1) ||
        !compare_item(p,s,1)) return 0;
    s->old_signature = s->signature;
  }
  return check_edges(p);
}

static int immutable(Plan *p, Item *s) {
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"INSERT INTO objects VALUES(?1,?2,?3,?4,?5,?6) "
               "ON CONFLICT(hash) DO NOTHING",p->r)) return 0;
  int rc = bind_text(q,1,s->hash);
  if (rc == SQLITE_OK) rc = bind_text(q,2,s->signature);
  if (rc == SQLITE_OK) rc = bind_text(q,3,s->syntax);
  if (rc == SQLITE_OK) rc = bind_bytes(q,4,&s->image);
  if (rc == SQLITE_OK) rc = sqlite3_bind_int64(q,5,s->inferred);
  if (rc == SQLITE_OK) rc = sqlite3_bind_int64(q,6,s->obligations);
  return done(p->db,q,rc,p->r) && compare_item(p,s,0);
}

int save_item(Plan *p, Item *s) {
  if (!immutable(p,s)) return 0;
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"INSERT INTO names VALUES(?1,?2,?3,?4) ON CONFLICT(slot) "
               "DO UPDATE SET hash=excluded.hash,role=excluded.role",p->r)) return 0;
  int rc = sqlite3_bind_int(q,1,s->slot);
  if (rc == SQLITE_OK) rc = bind_text(q,2,s->name);
  if (rc == SQLITE_OK) rc = bind_text(q,3,s->hash);
  if (rc == SQLITE_OK) rc = bind_text(q,4,s->role);
  if (!done(p->db,q,rc,p->r)) return 0;
  char checksum[KEY_SIZE];
  recipe_key(s,s->hash,checksum);
  if (!prepare(p->db,&q,"INSERT INTO recipes VALUES(?1,?2,?3,?4) ON CONFLICT(slot) "
               "DO UPDATE SET source=excluded.source,graph=excluded.graph,"
               "checksum=excluded.checksum",p->r)) return 0;
  rc = sqlite3_bind_int(q,1,s->slot);
  if (rc == SQLITE_OK) rc = bind_text(q,2,s->source);
  if (rc == SQLITE_OK) rc = bind_bytes(q,3,&s->recipe);
  if (rc == SQLITE_OK) rc = bind_text(q,4,checksum);
  return done(p->db,q,rc,p->r);
}

static int insert_reference(Plan *p, Item *s, Item *target) {
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"INSERT INTO links VALUES(?1,?2)",p->r)) return 0;
  int rc = sqlite3_bind_int(q,1,s->slot);
  if (rc == SQLITE_OK) rc = sqlite3_bind_int(q,2,target->slot);
  if (!done(p->db,q,rc,p->r)) return 0;
  if (!prepare(p->db,&q,"INSERT INTO edges VALUES(?1,?2) ON CONFLICT DO NOTHING",p->r))
    return 0;
  rc = bind_text(q,1,s->hash);
  if (rc == SQLITE_OK) rc = bind_text(q,2,target->hash);
  return done(p->db,q,rc,p->r);
}

int save_edges(Plan *p) {
  for (int i=1;i<=p->count;i++) {
    Item *s = p->items+i;
    if (!s->edited && !s->changed) continue;
    sqlite3_stmt *q = NULL;
    if (!prepare(p->db,&q,"DELETE FROM links WHERE owner=?1",p->r)) return 0;
    if (!done(p->db,q,sqlite3_bind_int(q,1,i),p->r)) return 0;
    for (int j=1;j<=p->count;j++)
      if (s->deps[j] && !insert_reference(p,s,p->items+j)) return 0;
  }
  return check_edges(p);
}

int check_edges(Plan *p) {
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"SELECT owner,target FROM links",p->r)) return 0;
  int rc;
  while ((rc=sqlite3_step(q)) == SQLITE_ROW) {
    if (sqlite3_column_type(q,0) != SQLITE_INTEGER ||
        sqlite3_column_type(q,1) != SQLITE_INTEGER) {
      problem(p,NULL,"STORE_FORMAT","malformed dependency link");
      break;
    }
    sqlite3_int64 raw_i = sqlite3_column_int64(q,0);
    sqlite3_int64 raw_j = sqlite3_column_int64(q,1);
    if (raw_i < 1 || raw_i > p->count || raw_j < 1 || raw_j > p->count ||
        p->items[(int)raw_i].deps[(int)raw_j] != 1) {
      problem(p,NULL,"STORE_CONTENT","unexpected dependency link");
      break;
    }
    p->items[(int)raw_i].deps[(int)raw_j] = 2;
  }
  if (!finish(p->db,q,rc == SQLITE_DONE,p->r)) return 0;
  for (int i=1;i<=p->count;i++) {
    for (int j=1;j<=p->count;j++) {
      unsigned char *v = &p->items[i].deps[j];
      if (*v == 1) return problem(p,p->items+i,"STORE_CONTENT","missing dependency");
      if (*v == 2) *v = 1;
    }
  }
  if (!prepare(p->db,&q,
      "WITH live(a,b) AS (SELECT s.hash,t.hash FROM links l "
      "JOIN names s ON s.slot=l.owner JOIN names t ON t.slot=l.target),"
      "saved(a,b) AS (SELECT owner,target FROM edges WHERE owner IN (SELECT hash FROM names)) "
      "SELECT 1 FROM (SELECT * FROM live EXCEPT SELECT * FROM saved) UNION ALL "
      "SELECT 1 FROM (SELECT * FROM saved EXCEPT SELECT * FROM live) LIMIT 1",p->r)) return 0;
  rc = sqlite3_step(q);
  if (rc == SQLITE_ROW) problem(p,NULL,"STORE_CONTENT","resolved edges disagree with names");
  return finish(p->db,q,rc == SQLITE_DONE,p->r);
}
