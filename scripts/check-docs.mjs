#!/usr/bin/env node
// Automated pre-push quality & security gate for modern-ffmpeg-cpp (Public repo)
// Checks: UTF-8/BOM/weird chars, broken relative markdown links, secrets, hardcoded personal paths, forbidden binaries.

import fs from "node:fs";
import path from "node:path";
import { execSync } from "node:child_process";

const repoRoot = path.resolve(
  path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, "$1")),
  ".."
);

const errors = [];

// 1. Check Git tracked files for forbidden binaries or secret filenames
let trackedFiles = [];
try {
  trackedFiles = execSync("git ls-files", { cwd: repoRoot, encoding: "utf8" })
    .split(/\r?\n/)
    .map((s) => s.trim())
    .filter(Boolean);
} catch (err) {
  console.error("[pre-push] Failed to list tracked files:", err.message);
  process.exit(1);
}

const forbiddenExt = new Set([
  ".mp4", ".mkv", ".mov", ".avi", ".wav", ".dll", ".lib",
  ".exe", ".so", ".dylib", ".key", ".pem", ".ppk",
]);
for (const rel of trackedFiles) {
  const ext = path.extname(rel).toLowerCase();
  if (forbiddenExt.has(ext) || path.basename(rel) === ".env") {
    errors.push(`[${rel}] Forbidden binary/secret file is tracked by git`);
  }
}

// 2. Generic secret & personal-path patterns (no personal identifiers stored here)
const secretPatterns = [
  { name: "Private key block", re: /BEGIN [A-Z ]*PRIVATE KEY/ },
  { name: "GitHub token", re: /\bgh[pousr]_[A-Za-z0-9]{20,}\b/ },
  { name: "API key (sk-)", re: /\bsk-[A-Za-z0-9]{20,}\b/ },
  { name: "Personal Windows user path", re: /C:[\\/]Users[\\/](?!<)[A-Za-z0-9._-]+/i },
  { name: "Hardcoded local workspace path", re: /D:[\\/]Project[\\/]/i },
];

const stalePatterns = [
  { name: "Old repo name", re: /ffmpeg-cpp-to-electron/i },
  { name: "Old recipes/ path", re: /\brecipes\//i },
];

const linkRe = /\[([^\]]+)\]\(([^)]+)\)/g;

const docFiles = trackedFiles.filter(
  (rel) => rel.toLowerCase().endsWith(".md") || path.basename(rel) === "llms.txt"
);

for (const rel of docFiles) {
  const full = path.join(repoRoot, rel);
  if (!fs.existsSync(full)) continue;

  const raw = fs.readFileSync(full);
  if (raw.length >= 3 && raw[0] === 0xef && raw[1] === 0xbb && raw[2] === 0xbf) {
    errors.push(`[${rel}] UTF-8 BOM found (remove BOM)`);
  }

  const text = raw.toString("utf8");
  if (text.includes("\uFFFD")) {
    errors.push(`[${rel}] Contains invalid UTF-8 replacement character (U+FFFD)`);
  }

  const lines = text.split(/\r?\n/);
  let inCode = false;

  lines.forEach((line, idx) => {
    const ln = idx + 1;
    if (line.trim().startsWith("```")) {
      inCode = !inCode;
      return;
    }

    for (const ch of line) {
      const code = ch.charCodeAt(0);
      if (code < 32 && ch !== "\t") {
        errors.push(`[${rel}:${ln}] Unexpected control character 0x${code.toString(16)}`);
      }
    }

    for (const { name, re } of secretPatterns) {
      if (re.test(line)) {
        errors.push(`[${rel}:${ln}] Blocked pattern (${name}): ${line.trim().slice(0, 80)}`);
      }
    }

    for (const { name, re } of stalePatterns) {
      if (re.test(line)) {
        errors.push(`[${rel}:${ln}] Stale reference (${name}): ${line.trim().slice(0, 80)}`);
      }
    }

    if (!inCode) {
      linkRe.lastIndex = 0;
      let m;
      while ((m = linkRe.exec(line)) !== null) {
        const target = m[2].trim();
        if (/^(https?:|mailto:|#)/i.test(target)) continue;
        const noAnchor = target.split("#")[0];
        if (!noAnchor) continue;
        const resolved = path.resolve(path.dirname(full), noAnchor);
        if (!fs.existsSync(resolved)) {
          errors.push(`[${rel}:${ln}] Broken relative link -> '${target}'`);
        }
      }
    }
  });
}

// 3. Scan tracked source files for hardcoded secrets
const codeFiles = trackedFiles.filter(
  (rel) => /\.(hpp|h|cpp|c|ps1|bat|yml|yaml|txt)$/i.test(rel) && rel !== "scripts/check-docs.mjs"
);
for (const rel of codeFiles) {
  const full = path.join(repoRoot, rel);
  if (!fs.existsSync(full)) continue;
  const text = fs.readFileSync(full, "utf8");
  text.split(/\r?\n/).forEach((line, idx) => {
    for (const { name, re } of secretPatterns) {
      if (re.test(line)) {
        errors.push(`[${rel}:${idx + 1}] Blocked pattern (${name})`);
      }
    }
  });
}

if (errors.length > 0) {
  console.error(`\n[pre-push] FAILED with ${errors.length} issue(s):`);
  for (const e of errors) console.error("  - " + e);
  process.exit(1);
}

console.log(`[pre-push] OK — ${docFiles.length} docs & ${trackedFiles.length} tracked files verified clean.`);
