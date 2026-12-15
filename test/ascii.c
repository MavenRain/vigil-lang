/* Enforce ASCII outside design/DESIGN.md and no en-dash or em-dash anywhere. */
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int check_file(const char *path, int allow_utf8, unsigned *files) {
  FILE *f = fopen(path,"rb");
  if (!f) {
    fprintf(stderr,"FAIL ascii: cannot open %s\n",path);
    return 0;
  }
  int ok = 1, c;
  unsigned line = 1, state = 0;
  while ((c = fgetc(f)) != EOF) {
    unsigned b = (unsigned)c;
    if (b == '\n') ++line;
    if (!allow_utf8 && b >= 0x80u) {
      fprintf(stderr,"FAIL ascii: %s:%u: non-ASCII byte 0x%02x\n",path,line,b);
      ok = 0;
      break;
    }
    if (state == 0) state = b == 0xe2u ? 1 : 0;
    else if (state == 1) state = b == 0x80u ? 2 : (b == 0xe2u ? 1 : 0);
    else {
      if (b == 0x93u || b == 0x94u) {
        fprintf(stderr,"FAIL ascii: %s:%u: prohibited dash\n",path,line);
        ok = 0;
        break;
      }
      state = b == 0xe2u ? 1 : 0;
    }
  }
  if (ferror(f)) {
    fprintf(stderr,"FAIL ascii: read error in %s\n",path);
    ok = 0;
  }
  if (fclose(f)) ok = 0;
  ++(*files);
  return ok;
}

static int walk(const char *dir, unsigned *files) {
  DIR *d = opendir(dir);
  if (!d) {
    fprintf(stderr,"FAIL ascii: cannot open directory %s\n",dir);
    return 0;
  }
  int ok = 1;
  struct dirent *e;
  while ((e = readdir(d)) != NULL) {
    const char *name = e->d_name;
    if (!strcmp(name,".") || !strcmp(name,"..")) continue;
    if (!strcmp(dir,".") && (!strcmp(name,".git") || !strcmp(name,"build"))) continue;
    char path[1024];
    int n = !strcmp(dir,".")
      ? snprintf(path,sizeof path,"%s",name)
      : snprintf(path,sizeof path,"%s/%s",dir,name);
    if (n < 0 || (size_t)n >= sizeof path) {
      fprintf(stderr,"FAIL ascii: path too long under %s\n",dir);
      ok = 0;
      continue;
    }
    struct stat st;
    if (lstat(path,&st) != 0) {
      fprintf(stderr,"FAIL ascii: cannot stat %s\n",path);
      ok = 0;
      continue;
    }
    if (S_ISLNK(st.st_mode)) continue;
    if (S_ISDIR(st.st_mode)) ok &= walk(path,files);
    else if (S_ISREG(st.st_mode)) ok &= check_file(path,!strcmp(path,"design/DESIGN.md"),files);
  }
  if (closedir(d)) ok = 0;
  return ok;
}

int main(void) {
  unsigned files = 0;
  int ok = walk(".",&files);
  if (!ok || !files) return 1;
  if (printf("ASCII check: %u files checked\n",files) < 0) return 2;
  return 0;
}
