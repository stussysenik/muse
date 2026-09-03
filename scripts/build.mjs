// Build the Muse store server. Aviation law: fail loudly on any compile
// error, exit non-zero. The C++ compiler is the gate.
import { spawnSync } from "node:child_process";
import { mkdirSync } from "node:fs";

const INC = [
  "-I", "src/kernel/include",
  "-I", "src/emit/include",
  "-I", "src/store",
  "-I", "src/layout",
  "-I", "src/pages",
].join(" ");

mkdirSync("build", { recursive: true });

const cmd = `g++ -std=c++17 -O2 -pthread ${INC} src/store/server.cpp -o build/muse_store`;
const r = spawnSync(cmd, { shell: true, stdio: "inherit" });

if (r.status !== 0) {
  console.error("\n[muse] build failed.");
  process.exit(1);
}
console.log("[muse] build OK -> build/muse_store");
