// Runs entries of a langc Wasm module and prints each result as `langc eval`
// does: a number, or `trap` when the module traps.
// Usage: node test/run-wasm.mjs FILE NAME [ARGS...]
//        node test/run-wasm.mjs FILE -   (one `NAME [ARGS...]` line on stdin per call)
import { readFileSync } from "node:fs";

// The optional --vigil HOST supplies a guest guard for local role calls.
const host = process.argv[2] === "--vigil";
const [file, name, ...args] = process.argv.slice(host ? 4 : 2);
if (file === undefined || name === undefined) {
  process.stderr.write("usage: node test/run-wasm.mjs FILE NAME [ARGS...] | FILE -\n");
  process.exit(2);
}
const imports = {};
if (host) {
  const guard = new WebAssembly.Module(readFileSync(process.argv[3]));
  imports.vigil = new WebAssembly.Instance(guard, {}).exports;
}
const instance = new WebAssembly.Instance(new WebAssembly.Module(readFileSync(file)), imports);

const call = ([entry, ...words]) => {
  const fn = instance.exports[entry];
  if (typeof fn !== "function") throw new Error(`no exported entry '${entry}'`);
  // Check before JS can ignore extra arguments or wrap a BigInt to i64.
  if (host && (words.length !== fn.length || words.some((x) =>
      !x.length || x.length > 20 || /[^0-9]/.test(x) || BigInt(x) > 0xffffffffffffffffn))) {
    process.stderr.write("invalid role arguments\n");
    process.exit(2);
  }
  try {
    return BigInt.asUintN(64, fn(...words.map(BigInt))).toString();
  } catch (e) {
    if (e instanceof WebAssembly.RuntimeError) return "trap";
    throw e;
  }
};

const calls = name === "-"
  ? readFileSync(0, "utf8").split("\n").filter((line) => line !== "").map((line) => line.split(" "))
  : [[name, ...args]];
process.stdout.write(calls.map((c) => call(c) + "\n").join(""));
