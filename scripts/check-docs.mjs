#!/usr/bin/env node
// Automated pre-push quality, security & license compliance gate for modern-ffmpeg-cpp (Public repo)
// Checks: UTF-8/BOM/weird chars, broken relative markdown links, secrets, hardcoded personal paths,
// forbidden binaries, mandatory license/third-party notices, pinned release URLs, and version sync.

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

// Include both tracked docs and mandatory newly added compliance/release docs in working tree
const mandatoryDocs = [
  "THIRD_PARTY_NOTICES.md",
  "CHANGELOG.md",
];
const docSet = new Set(
  trackedFiles.filter((rel) => rel.toLowerCase().endsWith(".md") || path.basename(rel) === "llms.txt")
);
for (const rel of mandatoryDocs) {
  if (fs.existsSync(path.join(repoRoot, rel))) {
    docSet.add(rel);
  }
}
const docsDir = path.join(repoRoot, "docs");
function collectMarkdownRecursive(absDir, relPrefix) {
  if (!fs.existsSync(absDir)) return;
  for (const entry of fs.readdirSync(absDir, { withFileTypes: true })) {
    const absPath = path.join(absDir, entry.name);
    const relPath = path.posix.join(relPrefix, entry.name);
    if (entry.isDirectory()) {
      collectMarkdownRecursive(absPath, relPath);
    } else if (entry.isFile() && entry.name.toLowerCase().endsWith(".md")) {
      docSet.add(relPath);
    }
  }
}
collectMarkdownRecursive(docsDir, "docs");
const docFiles = Array.from(docSet).sort();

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

// 4. Mandatory license & third-party compliance notice gate
const requiredNoticeFiles = [
  { rel: "LICENSE", mustMatch: [/MIT License/i] },
  { rel: "THIRD_PARTY_NOTICES.md", mustMatch: [/Corresponding Source/i, /LGPL-3\.0\.txt/, /GPL-3\.0\.txt/, /SDL3-ZLIB\.txt/, /SHA-256/i] },
  { rel: "licenses/LGPL-3.0.txt", mustMatch: [/GNU LESSER GENERAL PUBLIC LICENSE/i, /Version 3/i] },
  { rel: "licenses/GPL-3.0.txt", mustMatch: [/GNU GENERAL PUBLIC LICENSE/i, /Version 3/i] },
  { rel: "licenses/SDL3-ZLIB.txt", mustMatch: [/Sam Lantinga/i, /Permission is granted/i] },
  { rel: "CHANGELOG.md", mustMatch: [/release\/vX\.Y\.Z/i] },
];

for (const item of requiredNoticeFiles) {
  const full = path.join(repoRoot, item.rel);
  if (!fs.existsSync(full)) {
    errors.push(`[compliance] Missing required license/notice file: ${item.rel}`);
    continue;
  }
  const stat = fs.statSync(full);
  if (stat.size === 0) {
    errors.push(`[compliance] Required license/notice file is empty: ${item.rel}`);
    continue;
  }
  const content = fs.readFileSync(full, "utf8");
  for (const re of item.mustMatch) {
    if (!re.test(content)) {
      errors.push(`[compliance] ${item.rel} is missing expected clause matching ${re}`);
    }
  }
}

// 5. Verify release.yml bundles all required notices & pins dependencies (no floating latest URLs)
const releaseYmlPath = path.join(repoRoot, ".github/workflows/release.yml");
if (fs.existsSync(releaseYmlPath)) {
  const relYml = fs.readFileSync(releaseYmlPath, "utf8");
  for (const needle of ["THIRD_PARTY_NOTICES.md", "LGPL-3.0.txt", "GPL-3.0.txt", "SDL3-ZLIB.txt", "SHA256"]) {
    if (!relYml.includes(needle)) {
      errors.push(`[compliance] .github/workflows/release.yml must include/verify '${needle}'`);
    }
  }
  if (/releases\/download\/latest\/|releases\/latest/i.test(relYml)) {
    errors.push("[compliance] .github/workflows/release.yml must not use floating 'latest' dependency URLs");
  }
}

const ciYmlPath = path.join(repoRoot, ".github/workflows/ci.yml");
if (fs.existsSync(ciYmlPath)) {
  const ciYml = fs.readFileSync(ciYmlPath, "utf8");
  if (/releases\/download\/latest\/|releases\/latest/i.test(ciYml)) {
    errors.push("[compliance] .github/workflows/ci.yml must not use floating 'latest' dependency URLs");
  }
}

const setupPs1Path = path.join(repoRoot, "scripts/setup-deps.ps1");
if (fs.existsSync(setupPs1Path)) {
  const ps1 = fs.readFileSync(setupPs1Path, "utf8");
  if (/releases\/latest/i.test(ps1)) {
    errors.push("[compliance] scripts/setup-deps.ps1 must not use floating 'releases/latest' API URLs");
  }
  if (!/Get-FileHash/i.test(ps1)) {
    errors.push("[compliance] scripts/setup-deps.ps1 must verify downloaded archives with SHA-256");
  }
}

// 6. Verify CMakeLists.txt version matches src/domain/include/mff/domain/version.hpp
let projectVersion = null;
const cmakePath = path.join(repoRoot, "CMakeLists.txt");
const verHppPath = path.join(repoRoot, "src/domain/include/mff/domain/version.hpp");
if (fs.existsSync(cmakePath) && fs.existsSync(verHppPath)) {
  const cm = fs.readFileSync(cmakePath, "utf8");
  const vh = fs.readFileSync(verHppPath, "utf8");
  const cmMatch = cm.match(/project\(modern_ffmpeg_cpp\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)/);
  const vhMatch = vh.match(/kVersion\s*=\s*"([0-9]+\.[0-9]+\.[0-9]+)"/);
  if (!cmMatch || !vhMatch) {
    errors.push("[version] Could not parse VERSION in CMakeLists.txt or kVersion in version.hpp");
  } else if (cmMatch[1] !== vhMatch[1]) {
    errors.push(`[version] Version mismatch: CMakeLists.txt (${cmMatch[1]}) != version.hpp (${vhMatch[1]})`);
  } else {
    projectVersion = cmMatch[1];
  }

  // 7. Verify Linux apt instructions list every required FFmpeg module from CMakeLists.txt
  const pkgBlock = cm.match(/pkg_check_modules\(FFMPEG\s+REQUIRED\s+IMPORTED_TARGET([\s\S]*?)\)/);
  if (pkgBlock) {
    const reqLibs = pkgBlock[1]
      .split(/\s+/)
      .map((s) => s.trim())
      .filter((s) => /^lib[a-z0-9]+$/i.test(s));
    for (const docRel of ["README.md", "README.ko.md", "docs/GETTING-STARTED.md"]) {
      const full = path.join(repoRoot, docRel);
      if (!fs.existsSync(full)) continue;
      const content = fs.readFileSync(full, "utf8");
      for (const lib of reqLibs) {
        const devPkg = `${lib}-dev`;
        if (!content.includes(devPkg)) {
          errors.push(`[docs-sync] ${docRel} is missing required Linux apt package '${devPkg}' (required by CMakeLists.txt)`);
        }
      }
    }
  }
} else {
  errors.push("[version] Missing CMakeLists.txt or src/domain/include/mff/domain/version.hpp");
}

// 8. Beginner documentation presence & README cross-link gate
const requiredBeginnerDocs = [
  "docs/GETTING-STARTED.md",
  "docs/HW-DECODE-GUIDE.md",
  "docs/FFMPEG-CONCEPTS.md",
  "docs/FAQ-TROUBLESHOOTING.md",
  "docs/TUTORIAL-PATH.md",
  "docs/COOKBOOK-INDEX.md",
];
for (const docRel of requiredBeginnerDocs) {
  if (!fs.existsSync(path.join(repoRoot, docRel))) {
    errors.push(`[beginner-docs] Missing required guide: ${docRel}`);
  }
}
for (const readmeRel of ["README.md", "README.ko.md"]) {
  const full = path.join(repoRoot, readmeRel);
  if (!fs.existsSync(full)) continue;
  const content = fs.readFileSync(full, "utf8");
  for (const docRel of requiredBeginnerDocs) {
    if (!content.includes(docRel)) {
      errors.push(`[beginner-docs] ${readmeRel} must link to '${docRel}'`);
    }
  }
}

// 9. Example README EN/KR parity, FFmpeg source link, and tutorial-path navigation gate
const examplesDir = path.join(repoRoot, "examples");
if (fs.existsSync(examplesDir)) {
  for (const entry of fs.readdirSync(examplesDir, { withFileTypes: true })) {
    if (!entry.isDirectory()) continue;
    const rel = path.posix.join("examples", entry.name, "README.md");
    const full = path.join(repoRoot, rel);
    if (!fs.existsSync(full)) {
      errors.push(`[examples] Missing README.md in examples/${entry.name}/`);
      continue;
    }
    const content = fs.readFileSync(full, "utf8");
    if (!content.includes("## Part A — English")) {
      errors.push(`[examples] ${rel} is missing '## Part A — English' section`);
    }
    if (!content.includes("## Part B — 한국어")) {
      errors.push(`[examples] ${rel} is missing '## Part B — 한국어' section`);
    }
    if (!content.includes("src/adapters/")) {
      errors.push(`[examples] ${rel} must link directly to its implementation under 'src/adapters/'`);
    }
    if (!content.includes("TUTORIAL-PATH.md")) {
      errors.push(`[examples] ${rel} must link to 'TUTORIAL-PATH.md'`);
    }
  }
}

// 10. llms.txt version sync & stale marker gate
const llmsPath = path.join(repoRoot, "llms.txt");
if (fs.existsSync(llmsPath) && projectVersion) {
  const llms = fs.readFileSync(llmsPath, "utf8");
  if (/Release v[0-9]+\.[0-9]+\.[0-9]+\s+RC/i.test(llms)) {
    errors.push("[docs-sync] llms.txt still contains a stale 'RC' release label");
  }
  if (!llms.includes(`Release v${projectVersion}`)) {
    errors.push(`[docs-sync] llms.txt does not match current project version 'Release v${projectVersion}'`);
  }
}

// 11. site/index.html local relative asset link gate
const siteIndexPath = path.join(repoRoot, "site/index.html");
if (fs.existsSync(siteIndexPath)) {
  const html = fs.readFileSync(siteIndexPath, "utf8");
  if (html.includes("곧 추가될 SDL3")) {
    errors.push("[site] site/index.html still contains stale pre-v0.2.0 SDL3 copy");
  }
  const assetRe = /(?:src|href)="(\.\/[^"]+)"/g;
  let am;
  while ((am = assetRe.exec(html)) !== null) {
    const relAsset = am[1].replace(/^\.\//, "");
    const inSite = fs.existsSync(path.join(repoRoot, "site", relAsset));
    const inDocs = fs.existsSync(path.join(repoRoot, "docs", relAsset));
    if (!inSite && !inDocs) {
      errors.push(`[site] site/index.html references missing local asset './${relAsset}'`);
    }
  }
}

if (errors.length > 0) {
  console.error(`\n[pre-push] FAILED with ${errors.length} issue(s):`);
  for (const e of errors) console.error("  - " + e);
  process.exit(1);
}

console.log(`[pre-push] OK — ${docFiles.length} docs, ${trackedFiles.length} tracked files, licenses & version sync verified clean.`);
