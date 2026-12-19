/* Exercise the public compiler in fresh processes. No shell or database. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define FILES "test/s13/"
#define OK "{\"schema\":\"vigil-check-v1\",\"ok\":true,\"counts\":{"
#define BAD "{\"schema\":\"vigil-check-v1\",\"ok\":false,\"counts\":{"
#define RPC "{\"jsonrpc\":\"2.0\","
#define INIT RPC "\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-06-18\",\"capabilities\":{},\"clientInfo\":{\"name\":\"test\",\"version\":\"1\"}}}\n"
#define READY RPC "\"method\":\"notifications/initialized\"}\n"
#define CALL RPC "\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":"
#define SOURCE "\",\"arguments\":{\"source\":\""
#define END "\"}}}\n"

static int failures, checks;
static char out[65536], err[4096], golden[65536];
static const char *compiler;

static void expect(int yes, const char *what) {
  ++checks;
  if (!yes) {
    ++failures;
    fprintf(stderr,"FAIL %s\n  stdout %.240s\n  stderr %.160s\n",what,out,err);
  }
}

static int read_all(FILE *f, char *buf, size_t cap) {
  if (fseek(f,0,SEEK_SET)) return 0;
  size_t n = fread(buf,1,cap-1,f);
  buf[n] = 0;
  return !ferror(f) && feof(f) && !memchr(buf,0,n);
}

static int run(const char *verb, const char *arg, const char *file, const char *input) {
  FILE *in = tmpfile(), *output = tmpfile(), *error = tmpfile();
  int result = -1, status = 0;
  out[0] = err[0] = 0;
  if (!in || !output || !error || fputs(input,in) < 0 || fseek(in,0,SEEK_SET)) goto done;
  pid_t pid = fork();
  if (!pid) {
    if (dup2(fileno(in),0) < 0 || dup2(fileno(output),1) < 0 || dup2(fileno(error),2) < 0)
      _exit(125);
    execl(compiler,compiler,verb,arg,file,(char *)NULL);
    _exit(126);
  }
  if (pid < 0) goto done;
  while (waitpid(pid,&status,0) < 0) if (errno != EINTR) goto done;
  if (WIFEXITED(status) && read_all(output,out,sizeof out) && read_all(error,err,sizeof err))
    result = WEXITSTATUS(status);
done:
  if (in && fclose(in)) result = -1;
  if (output && fclose(output)) result = -1;
  if (error && fclose(error)) result = -1;
  fprintf(stderr,"%s %s %s exit %d\n",verb,arg ? arg : "",file ? file : "",result);
  return result;
}

static void refusal(const char *file, const char *code, const char *def, const char *counts) {
  int status = run("check","--json",file,"");
  expect(status == 1 && !strncmp(out,BAD,strlen(BAD)) && strstr(out,counts) &&
         strstr(out,code) && strstr(out,def) && strstr(out,"\"hint\":\"") &&
         !strstr(out,"\"hint\":\"\"") && strstr(out,"\"line\":") && strstr(out,"\"col\":") &&
         strstr(err,code) && strchr(out,'\n') == out+strlen(out)-1,file);
  char saved[sizeof err];
  strcpy(saved,err);
  expect(run("check",file,NULL,"") == 1 && !out[0] && !strcmp(err,saved),"same text diagnostic");
  expect(run("fmt",file,NULL,"") == 1 && !out[0] && !strcmp(err,saved),"formatter enforces admission");
}

static void cli(void) {
  static const char legacy[] =
    "langc: USAGE: -: langc check|abi|ir|role-abi PROG, eval PROG NAME [ARGS], "
    "build|roles PROG -o FILE, verifier PROG STEM CLAIM, calldata PROG OUTPUT PROOF CLAIM\n";
  expect(run("verifier",NULL,NULL,"") == 2 && !out[0] && !strcmp(err,legacy),
         "preserve verifier usage");
  expect(run("calldata",NULL,NULL,"") == 2 && !out[0] && !strcmp(err,legacy),
         "preserve calldata usage");
  expect(run("mcp","extra",NULL,"") == 2 && !out[0] && strstr(err,"check [--json] PROG") &&
         strstr(err,"fmt [--check] PROG") && strstr(err,"mcp"),"list all source tools");
  expect(run("fmt",FILES "endpoints.lang",NULL,"") == 0 && !err[0] &&
         strstr(out,"(at (atOne 1) i0) (fixed i1)") && strstr(out,"(pair 1 true)"),
         "only numeric equality dimensions become named endpoints");
  expect(run("check","--json","test/s2/refuse/args.lang","") == 1 &&
         strstr(out,"\"code\":\"SAFETY_ARITY\"") && strstr(out,"\"line\":1,\"col\":1"),
         "use the declaration position when a resource error has no term position");
  const char *file = FILES "accepted.lang";
  FILE *f = fopen(FILES "canonical.lang","rb");
  expect(f && read_all(f,golden,sizeof golden),"read expected canonical source");
  if (f) fclose(f);
  expect(run("check",file,NULL,"") == 0 && !strcmp(out,"ok\n") && !err[0],"original check");
  expect(run("check","--json",file,"") == 0 && !err[0] && !strcmp(out,
    OK "\"parsed\":14,\"typed\":14,\"laws_discharged\":6},\"diagnostics\":[]}\n"),"typed paths, alias, Pi and pair");
  expect(run("fmt",file,NULL,"") == 0 && !strcmp(out,golden) && !err[0],"canonical forms");
  expect(run("fmt",FILES "canonical.lang",NULL,"") == 0 && !strcmp(out,golden) && !err[0],"fixed point");
  expect(run("fmt","--check",file,"") == 1 && !out[0] && strstr(err,"FMT_DIFF"),"format difference");
  expect(run("fmt","--check",FILES "canonical.lang","") == 0 && !out[0] && !err[0],"silent canonical check");
  refusal(FILES "refuse/partial.lang","PATH_REFL","\"def\":\"wrong\",\"line\":3,\"col\":29,",
          "\"parsed\":4,\"typed\":2,\"laws_discharged\":1");
  refusal(FILES "refuse/syntax.lang","PARSE_EXPECT","\"def\":\"missing\"",
          "\"parsed\":1,\"typed\":0,\"laws_discharged\":0");
  refusal(FILES "refuse/name.lang","NAME_UNKNOWN","\"def\":\"needsEarlier\"",
          "\"parsed\":2,\"typed\":0,\"laws_discharged\":0");
  refusal(FILES "refuse/bounds.lang","SAFETY_WIDTH","\"def\":\"tooWide\"",
          "\"parsed\":2,\"typed\":2,\"laws_discharged\":1");
  expect(run("check","--json",FILES "no-\"such\\file","") == 2 && strstr(out,"\"code\":\"IO\"") &&
         strstr(out,"\\\"such\\\\file") && strstr(err,"IO"),"escaped file fault");
  expect(run("check","--json",NULL,"") == 2 && !out[0] && strstr(err,"USAGE"),"missing argument");
}

static int lines(void) {
  int n = 0;
  for (const char *p = out; *p; ++p) if (*p == '\n') ++n;
  return n;
}

static void protocol(void) {
  int status = run("mcp",NULL,NULL,
    INIT READY RPC "\"id\":\"x\\\"y\",\"method\":\"tools/list\"}\n"
    CALL "\"check_json" SOURCE "def p : Path Nat 1 1 := refl\\n" END
    CALL "\"fmt" SOURCE "def a:Flag:=flagNo" END
    CALL "\"check" SOURCE "def a : Nat := missing" END
    CALL "\"check" SOURCE "def a : Nat := 2" END);
  expect(status == 0 && !err[0] && lines() == 6,"one reply per request");
  expect(strstr(out,"\"protocolVersion\":\"2025-06-18\"") && strstr(out,"\"id\":\"x\\\"y\"") &&
         strstr(out,"\"name\":\"check_json\"") && strstr(out,"\"name\":\"fmt\"") &&
         strstr(out,"\"name\":\"check\""),"negotiation, ID and discovery");
  expect(strstr(out,"\\\"laws_discharged\\\":1") && strstr(out,"def a : Bool := false\\n") &&
         strstr(out,"\"isError\":true") && strstr(out,"NAME_UNKNOWN") &&
         strstr(out,"\"text\":\"ok\\n\""),"same tools, isolated source");
  status = run("mcp",NULL,NULL,INIT READY
    "{]\n" RPC "\"id\":22,\"method\":\"unknown\"}\n"
    CALL "\"fmt\",\"arguments\":{\"path\":\"x\"}}}\n"
    CALL "\"check_json" SOURCE "def x : Nat := 1\\u0000" END
    RPC "\"method\":\"notifications/cancelled\",\"params\":{\"requestId\":7}}\n"
    RPC "\"id\":44,\"method\":\"ping\"}\n");
  expect(status == 0 && !err[0] && lines() == 6 && strstr(out,"-32700") &&
         strstr(out,"-32601") && strstr(out,"-32602") && strstr(out,"LEX_NUL") &&
         strstr(out,"\"id\":44"),"malformed input, NUL and recovery");
}

/* The S2 gate checks the manifest against the directory. Exercise each
   of the same inputs through the public text, structured and format paths. */
static void corpus(void) {
  FILE *manifest = fopen("test/s2/refuse/expect.txt","rb");
  expect(manifest != NULL,"S2 refusal manifest");
  if (!manifest) return;
  char file[128], code[64], path[160], field[96], saved[sizeof err];
  int count = 0;
  while (count < 2048 && fscanf(manifest,"%127s %63s",file,code) == 2) {
    ++count;
    int n = snprintf(path,sizeof path,"test/s2/refuse/%s",file);
    int m = snprintf(field,sizeof field,"\"code\":\"%s\"",code);
    if (n < 0 || (size_t)n >= sizeof path || m < 0 || (size_t)m >= sizeof field) {
      expect(0,"bounded manifest field");
      break;
    }
    expect(run("check",path,NULL,"") == 1 && !out[0] && strstr(err,code),path);
    strcpy(saved,err);
    expect(run("check","--json",path,"") == 1 && !strncmp(out,BAD,strlen(BAD)) &&
           strstr(out,field) && strstr(out,"\"hint\":\"") &&
           strchr(out,'\n') == out+strlen(out)-1 && !strcmp(err,saved),path);
    expect(run("fmt",path,NULL,"") == 1 && !out[0] && !strcmp(err,saved),path);
  }
  int ok = count > 0 && feof(manifest) && !ferror(manifest);
  expect(fclose(manifest) == 0 && ok,"complete refusal scan");
}

static void framing(void) {
  int status = run("mcp",NULL,NULL,
    RPC "\"id\":0,\"method\":\"tools/list\"}\n"
    INIT READY
    RPC "\"id\":2,\"method\":\"initialize\"}\n"
    RPC "\"id\":3,\"method\":\"ping\",\"metho\\u0064\":\"other\"}\n"
    RPC "\"id\":4,\"method\":\"ping\",\"params\":{\"bad\":\"\\ud800\"}}\n"
    RPC "\"id\":5,\"method\":\"ping\",\"params\":{\"bad\":01}}\n"
    RPC "\"id\":6,\"method\":\"ping\",\"params\":{\"bad\":\"\xc0\x80\"}}\n"
    CALL "\"check_json" SOURCE "def a : Nat := true" END
    CALL "\"fmt" SOURCE "def n : Nat := 0\\ndef p : Path Nat n 1 := refl" END
    CALL "\"check_json" SOURCE "def q : Bool := tr\\u0075e" END
    RPC "\"id\":\"a\\u0000b\",\"method\":\"ping\"}");
  expect(!status && !err[0] && lines() == 11 && strstr(out,"-32002") &&
         strstr(out,"-32600") && strstr(out,"\"id\":\"a\\u0000b\""),"session order and final frame");
  const char *p = out;
  int bad = 0;
  while ((p = strstr(p,"-32700")) != NULL) { ++bad; p += 6; }
  expect(bad == 4,"duplicate decoded key, surrogate, number and UTF-8");
  expect(strstr(out,"TYPE_MISMATCH") && strstr(out,"PATH_REFL") &&
         strstr(out,"\\\"typed\\\":1") && strstr(out,"\\\"ok\\\":true"),
         "tools propagate refusals and accept escaped text");
  const size_t frame = 7u * 1048576u + 1;
  char *input = malloc(frame + 4096);
  expect(input != NULL,"frame buffer");
  if (!input) return;
  const char *start = INIT READY CALL "\"check_json" SOURCE;
  const char *end = END RPC "\"id\":10,\"method\":\"ping\"}\n";
  const size_t limits[] = {1048576u,1048577u,frame};
  for (size_t i = 0; i < 3; ++i) {
    strcpy(input,start);
    memset(input+strlen(start),' ',limits[i]);
    strcpy(input+strlen(start)+limits[i],end);
    status = run("mcp",NULL,NULL,input);
    const char *needle = i == 0 ? "\\\"ok\\\":true" : i == 1 ? "IO_SIZE" : "-32700";
    expect(!status && !err[0] && lines() == 3 && strstr(out,needle) && strstr(out,"\"id\":10"),
           "inclusive source cap and oversized frame recovery");
  }
  free(input);
}

static void examples(void) {
  const char *files[] = {"examples/skill/g1.lang","examples/skill/g2.lang",
                         "examples/skill/g3.lang","examples/skill/g4.lang"};
  for (size_t i = 0; i < sizeof files / sizeof files[0]; ++i) {
    expect(run("fmt","--check",files[i],"") == 0 && !out[0] && !err[0],files[i]);
    expect(run("check","--json",files[i],"") == 0 && !err[0] &&
           strstr(out,"\"laws_discharged\":1},\"diagnostics\":[]"),files[i]);
  }
  expect(run("check","--json","build/s12/suite.lang","") == 0 && !err[0] && !strcmp(out,
         OK "\"parsed\":1395,\"typed\":1395,\"laws_discharged\":271},\"diagnostics\":[]}\n"),
         "full S12 suite including six contracts");
}

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  compiler = argv[1];
  cli();
  protocol();
  framing();
  examples();
  corpus();
  printf("S13: %d checks, %d failures\n",checks,failures);
  return failures ? 1 : 0;
}
