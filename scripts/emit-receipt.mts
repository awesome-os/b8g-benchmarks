// Runs a compiled b8g benchmark binary with --json, validates the result, and writes an evidence receipt:
//   docs/evidence/<topic>/{RECEIPT.md, repro.sh, raw/results.json, SHA512SUMS.txt}
//
// usage: node scripts/emit-receipt.mts <binary> <topic>
// Node 24+ native TypeScript (erasable syntax only), zero dependencies.

import { createHash } from "node:crypto";
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { cpus, platform, arch, release, totalmem } from "node:os";
import { join, resolve } from "node:path";

interface BenchResult {
  name: string;
  iters: number;
  ns_per_op_median: number;
  ns_per_op_min: number;
  ns_per_op_max: number;
  ops_per_sec: number;
}

interface BenchOutput {
  schema: string;
  ok: boolean;
  trials: number;
  results: BenchResult[];
}

function fail(msg: string): never {
  console.error(`emit-receipt: ${msg}`);
  process.exit(1);
}

function tryRun(cmd: string, args: string[]): string {
  try {
    return execFileSync(cmd, args, { encoding: "utf8", stdio: ["ignore", "pipe", "ignore"], shell: process.platform === "win32" }).trim();
  } catch {
    return "";
  }
}

function sha512(bytes: Uint8Array | string): string {
  return createHash("sha512").update(bytes).digest("hex");
}

const [binary, topic] = process.argv.slice(2);
if (!binary || !topic) fail("usage: node scripts/emit-receipt.mts <binary> <topic>");
if (!/^[A-Za-z0-9._-]+$/.test(topic)) fail("topic may only contain letters, digits, '.', '_' and '-'");

const raw = execFileSync(resolve(binary), ["--json"], { encoding: "utf8" });
let out: BenchOutput;
try {
  out = JSON.parse(raw) as BenchOutput;
} catch (e) {
  fail(`binary did not print valid JSON: ${String(e)}`);
}

if (out.schema !== "awesome-os/b8g-bench/v1") fail(`unexpected schema: ${out.schema}`);
if (out.ok !== true) fail("benchmark reported ok=false");
if (!Array.isArray(out.results) || out.results.length < 3) fail("expected at least 3 results");
for (const r of out.results) {
  if (!(r.ns_per_op_median > 0) || !Number.isFinite(r.ns_per_op_median)) fail(`non-positive timing for ${r.name}`);
  if (!(r.ns_per_op_min <= r.ns_per_op_median && r.ns_per_op_median <= r.ns_per_op_max)) fail(`inconsistent min/median/max for ${r.name}`);
}

const dir = resolve("docs", "evidence", topic);
mkdirSync(join(dir, "raw"), { recursive: true });

const commit = tryRun("git", ["rev-parse", "HEAD"]) || "unknown";
const cc = process.env["B8G_TOOLCHAIN"] || tryRun("clang", ["--version"]).split("\n")[0] || "unknown";
const cpu = cpus()[0]?.model?.trim() ?? "unknown";
const date = new Date().toISOString();
const cmd = `${binary} --json`;

const rows = out.results
  .map((r) => `| \`${r.name}\` | ${r.iters} | ${r.ns_per_op_median.toFixed(3)} | ${r.ns_per_op_min.toFixed(3)} | ${r.ns_per_op_max.toFixed(3)} | ${Math.round(r.ops_per_sec)} |`)
  .join("\n");

const receipt = `# Receipt: b8g-benchmarks selftest (${topic})

- Date (UTC): ${date}
- Commit: ${commit}
- Machine: ${cpu}, ${Math.round(totalmem() / 2 ** 30)} GiB RAM, ${platform()} ${release()} ${arch()}
- GPU: not used (CPU microbenchmarks)
- Toolchain: ${cc}
- Command: \`${cmd}\`
- Trials: ${out.trials}, reported as median / min / max of per-trial ns per operation

## Results

| Benchmark | Iterations | Median ns/op | Min ns/op | Max ns/op | Ops/sec (median) |
| :--- | ---: | ---: | ---: | ---: | ---: |
${rows}

## Caveats

- Microbenchmarks on a shared machine; run-to-run noise is visible in the min/max columns.
- Compilers may optimize the tiny loops aggressively. \`b8g_ring_64b_step\` in particular is close to one cycle per step, so treat it as a regression canary, not an absolute figure.
- The FNV-1a implementation is checked against published test vectors before timing starts.

## Flags changed by this receipt

- \`isNativeBenchVerified\`: false -> true (only meaningful for the machine above)
`;

const repro = `#!/bin/sh
# Rebuild and re-run the selftest, then regenerate a receipt.
set -eu
mkdir -p build
clang -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude src/b8g_bench_selftest.c -o build/b8g_bench_selftest
node scripts/emit-receipt.mts build/b8g_bench_selftest ${topic}-repro
`;

writeFileSync(join(dir, "raw", "results.json"), JSON.stringify(out, null, 2) + "\n");
writeFileSync(join(dir, "RECEIPT.md"), receipt);
writeFileSync(join(dir, "repro.sh"), repro, { mode: 0o755 });

const files = ["RECEIPT.md", "repro.sh", "raw/results.json"];
const sums = files.map((f) => `${sha512(readFileSync(join(dir, f)))}  ${f}`).join("\n") + "\n";
writeFileSync(join(dir, "SHA512SUMS.txt"), sums);

console.log(`emit-receipt: OK -> ${dir}`);
for (const r of out.results) console.log(`  ${r.name}: ${r.ns_per_op_median.toFixed(3)} ns/op`);
