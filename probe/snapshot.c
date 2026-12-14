/* S1 SQLite probe. Pass [--keep] and a writable scratch directory.
 * Use only fresh files. Interleave two connections on one thread. */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#else
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "sqlite3.h"

static const char state[] =
    "SELECT a.rev || ',' || b.rev FROM items a, items b"
    " WHERE a.id = 1 AND b.id = 2";

static int failed(const char *step, sqlite3 *db) {
    const char *why = db == NULL ? NULL : sqlite3_errmsg(db);
    fprintf(stderr, "FAIL %s%s%s\n", step, why ? ": " : "", why ? why : "");
    return 0;
}

static int sql(sqlite3 *db, const char *text) {
    return sqlite3_exec(db, text, NULL, NULL, NULL) == SQLITE_OK ||
           failed(text, db);
}

/* Require exactly one row, with the expected value and no query error. */
static int expect(sqlite3 *db, const char *step, const char *text,
                  const char *expected) {
    sqlite3_stmt *stmt = NULL;
    int ok = 0;
    if (sqlite3_prepare_v2(db, text, -1, &stmt, NULL) != SQLITE_OK || !stmt)
        return failed(step, db);
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_count(stmt) == 1) {
        const unsigned char *s = sqlite3_column_text(stmt, 0);
        if (s && strcmp((const char *)s, expected) == 0 &&
            sqlite3_step(stmt) == SQLITE_DONE)
            ok = 1;
    }
    if (sqlite3_finalize(stmt) != SQLITE_OK || !ok)
        return failed(step, db);
    return printf("%s = %s\n", step, expected) >= 0;
}

static int absent(const char *path) {
    struct stat st;
    return stat(path, &st) == -1 && errno == ENOENT;
}

static int inspect_copy(const char *name, const char *label, const char *value) {
    sqlite3 *db = NULL;
    int ok = sqlite3_open_v2(name, &db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK;
    if (ok)
        ok = expect(db, label, state, value) &&
             expect(db, "integrity", "PRAGMA integrity_check", "ok");
    else
        failed(name, db);
    return sqlite3_close(db) == SQLITE_OK && ok;
}

/* Negative control only. Read the main file through its existing VFS
 * handle while no connection is writing. A second OS open/close here
 * could release POSIX locks. Never use this copy as an export. */
static int main_only(sqlite3 *db) {
    sqlite3_file *file = NULL;
    sqlite3_int64 size = 0;
    sqlite3_int64 pos = 0;
    unsigned char buf[4096];
    FILE *out;
    int ok = 1;
    if (sqlite3_file_control(db, "main", SQLITE_FCNTL_FILE_POINTER, &file)
            != SQLITE_OK || !file || !file->pMethods ||
        !file->pMethods->xFileSize || !file->pMethods->xRead ||
        file->pMethods->xFileSize(file, &size) != SQLITE_OK ||
        size <= 0 || size > 1024 * 1024)
        return failed("main file size", db);
    out = fopen("main-only.db", "wb");
    if (!out)
        return failed("open negative control", NULL);
    while (ok && pos < size) {
        int n = size - pos < (sqlite3_int64)sizeof(buf)
                    ? (int)(size - pos) : (int)sizeof(buf);
        ok = file->pMethods->xRead(file, buf, n, pos) == SQLITE_OK &&
             fwrite(buf, 1, (size_t)n, out) == (size_t)n;
        pos += n;
    }
    if (fclose(out) != 0 || !ok)
        return failed("copy main file", NULL);
    return inspect_copy("main-only.db", "main file alone", "1,1");
}

/* Read committed pages through SQLite and close a standalone file. */
static int snapshot(sqlite3 *source) {
    sqlite3 *dest = NULL;
    sqlite3_backup *copy;
    int ok = 0;
    if (sqlite3_open("snapshot.db", &dest) == SQLITE_OK) {
        copy = sqlite3_backup_init(dest, "main", source, "main");
        if (copy) {
            int rc = sqlite3_backup_step(copy, -1);
            ok = sqlite3_backup_finish(copy) == SQLITE_OK && rc == SQLITE_DONE;
        }
    }
    if (!ok)
        failed("snapshot", dest);
    else
        ok = expect(dest, "snapshot journal", "PRAGMA journal_mode=DELETE", "delete");
    if (sqlite3_close(dest) != SQLITE_OK || !ok)
        return 0;
    if (!absent("snapshot.db-wal") || !absent("snapshot.db-shm") ||
        !absent("snapshot.db-journal"))
        return failed("snapshot sidecar present", NULL);
    return inspect_copy("snapshot.db", "standalone snapshot", "2,2");
}

static int probe(sqlite3 *w, sqlite3 *r) {
    int frames = -1, done = -1;
    struct stat wal;
    if (!expect(w, "journal", "PRAGMA journal_mode=WAL", "wal") ||
        sqlite3_wal_autocheckpoint(w, 0) != SQLITE_OK ||
        !sql(w, "PRAGMA synchronous=FULL") ||
        !sql(w, "CREATE TABLE items(id INTEGER PRIMARY KEY, rev INTEGER NOT NULL)") ||
        !sql(w, "INSERT INTO items VALUES(1,1),(2,1)"))
        return failed("initialize", w);
    if (sqlite3_wal_checkpoint_v2(w, "main", SQLITE_CHECKPOINT_TRUNCATE,
                                  &frames, &done) != SQLITE_OK ||
        frames != 0 || done != 0)
        return failed("initial checkpoint", w);

    /* The first row stands for a definition, the other for its proof. */
    if (!expect(r, "reader before", state, "1,1") ||
        !sql(w, "BEGIN IMMEDIATE") ||
        !sql(w, "UPDATE items SET rev=2 WHERE id=1") ||
        !expect(w, "writer halfway", state, "2,1") ||
        !expect(r, "fresh reader halfway", state, "1,1") ||
        !sql(w, "UPDATE items SET rev=2 WHERE id=2") ||
        !expect(w, "writer before commit", state, "2,2") ||
        !sql(r, "BEGIN") ||
        !expect(r, "reader before commit", state, "1,1") ||
        !sql(w, "COMMIT") ||
        !expect(r, "same reader after commit", state, "1,1") ||
        !sql(r, "COMMIT") ||
        !expect(r, "fresh reader after commit", state, "2,2"))
        return 0;

    if (stat("live.db-wal", &wal) != 0 || wal.st_size <= 32 ||
        printf("live WAL bytes = %lld\n", (long long)wal.st_size) < 0)
        return failed("missing WAL frames", NULL);
    if (!main_only(w) || !snapshot(w))
        return 0;

    return sql(w, "BEGIN IMMEDIATE") &&
           sql(w, "UPDATE items SET rev=3 WHERE id=1") &&
           expect(w, "writer before rollback", state, "3,2") &&
           expect(r, "reader before rollback", state, "2,2") &&
           sql(w, "ROLLBACK") &&
           expect(r, "reader after rollback", state, "2,2");
}

static void cleanup_dir(const char *dir) {
    static const char *const files[] = {
        "live.db", "live.db-wal", "live.db-shm", "live.db-journal",
        "main-only.db", "main-only.db-wal", "main-only.db-shm",
        "main-only.db-journal",
        "snapshot.db", "snapshot.db-wal", "snapshot.db-shm",
        "snapshot.db-journal"
    };
    size_t i;
    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++)
        (void)unlink(files[i]);
    if (chdir("..") == 0)
        (void)rmdir(dir);
}

int main(int argc, char **argv) {
    char dir[] = "vigil-wal.XXXXXX";
    const char *base = NULL;
    sqlite3 *w = NULL;
    sqlite3 *r = NULL;
    int keep = 0;
    int ok = 0;
    if (sqlite3_libversion_number() != SQLITE_VERSION_NUMBER ||
        sqlite3_libversion_number() != 3054001 || sqlite3_threadsafe() != 0) {
        failed("expected matching single-thread SQLite 3.54.1", NULL);
        return 1;
    }
    if (argc == 2 && strcmp(argv[1], "--keep") != 0) {
        base = argv[1];
    } else if (argc == 3 && strcmp(argv[1], "--keep") == 0) {
        keep = 1;
        base = argv[2];
    } else {
        failed("scratch directory", NULL);
        return 1;
    }
    if (chdir(base) != 0 || !mkdtemp(dir)) {
        failed("scratch directory", NULL);
        return 1;
    }
    if (chdir(dir) != 0) {
        if (!keep)
            (void)rmdir(dir);
        failed("scratch directory", NULL);
        return 1;
    }
    if (printf("SQLite %s in %s\n", sqlite3_libversion(), dir) < 0) {
        if (!keep)
            cleanup_dir(dir);
        failed("scratch directory", NULL);
        return 1;
    }
    if (sqlite3_open("live.db", &w) != SQLITE_OK)
        failed("writer open", w);
    else if (sqlite3_open_v2("live.db", &r, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK)
        failed("reader open", r);
    else
        ok = probe(w, r);
    if (sqlite3_close(r) != SQLITE_OK)
        ok = failed("close reader", NULL);
    if (sqlite3_close(w) != SQLITE_OK)
        ok = failed("close writer", NULL);
    if (ok)
        ok = inspect_copy("live.db", "reopened original", "2,2");
    if (!keep)
        cleanup_dir(dir);
    if (!ok || puts("PASS") < 0 || fflush(stdout) != 0)
        return 1;
    return 0;
}
