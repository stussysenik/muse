// `pnpm dev`: build, then run the store server with live rebuild+restart on
// source change. Zero dependencies — only Node built-ins.
import { spawn, spawnSync } from "node:child_process";
import { watch } from "node:fs";

const PORT = process.env.PORT || "8080";
const SRC = ["src"];
const DEBOUNCE_MS = 300;

// Minimal debounce — no dependency on node:util's ESM exports.
function debounce(fn, ms) {
  let t = null;
  return (...args) => {
    if (t) clearTimeout(t);
    t = setTimeout(() => { t = null; fn(...args); }, ms);
  };
}

let child = null;

function build() {
  const r = spawnSync(
    "g++ -std=c++17 -O2 -pthread " +
      "-I src/kernel/include -I src/emit/include -I src/store " +
      "-I src/layout -I src/pages " +
      "src/store/server.cpp -o build/muse_store",
    { shell: true, stdio: "inherit" }
  );
  return r.status === 0;
}

function restart() {
  if (child) {
    child.removeAllListeners("exit");
    child.kill("SIGTERM");
  }
  child = spawn("./build/muse_store", [PORT], { stdio: "inherit" });
  child.on("exit", (code) => {
    if (code && code !== 0) {
      console.log(`\n[muse] server exited (${code}). waiting for changes…`);
    }
  });
}

const rebuild = debounce(() => {
  console.log("\n[muse] change detected — rebuilding…");
  if (build()) {
    console.log("[muse] rebuild OK — restarting server");
    restart();
  } else {
    console.log("[muse] rebuild failed — server not restarted");
  }
}, DEBOUNCE_MS);

// Initial build + start.
console.log("[muse] building…");
if (!build()) {
  console.error("[muse] initial build failed. fix errors and save to retry.");
} else {
  restart();
}

// Watch source trees.
for (const dir of SRC) {
  watch(dir, { recursive: true }, (_evt, fname) => {
    if (fname && /\.(cpp|h|hpp)$/.test(fname)) rebuild();
  });
}

console.log(`[muse] watching ${SRC.join(", ")} for changes. http://localhost:${PORT}`);

process.on("SIGINT", () => {
  if (child) child.kill("SIGTERM");
  process.exit(0);
});
