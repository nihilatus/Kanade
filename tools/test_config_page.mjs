// Verifies the client-side recipe analyzer and script syntax in
// src/config_page.inc and web/hotspot-mock.html against test/recipe_vectors.tsv.
//
//   node tools/test_config_page.mjs

import { readFile } from "node:fs/promises";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import vm from "node:vm";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");

function fail(message) {
  console.error(message);
  process.exit(1);
}

function expect(cond, message) {
  if (!cond) fail(message);
}

function between(text, startMark, endMark, label) {
  const s = text.indexOf(startMark);
  const e = text.indexOf(endMark, s + startMark.length);
  if (s < 0 || e < 0) fail(`missing ${label} markers`);
  return text.slice(s + startMark.length, e);
}

function unescapeVector(buf) {
  const out = [];
  let i = 0;
  while (i < buf.length) {
    if (buf[i] !== 0x5c) {
      out.push(buf[i]);
      i++;
      continue;
    }
    if (i + 1 >= buf.length) fail("trailing backslash in vector");
    const mark = buf[i + 1];
    i += 2;
    if (mark === 0x5c) out.push(0x5c);
    else if (mark === 0x74) out.push(0x09); // \t
    else if (mark === 0x6e) out.push(0x0a); // \n
    else if (mark === 0x72) out.push(0x0d); // \r
    else if (mark === 0x78) {
      const hex = buf.subarray(i, i + 2).toString("ascii");
      const val = Number.parseInt(hex, 16);
      if (Number.isNaN(val)) fail(`bad hex escape \\x${hex}`);
      out.push(val);
      i += 2;
    } else {
      fail(`unknown escape \\${String.fromCharCode(mark)}`);
    }
  }
  return new Uint8Array(out);
}

function splitBytes(buf, sepByte, limit = Infinity) {
  const parts = [];
  let start = 0;
  for (let i = 0; i < buf.length && parts.length + 1 < limit; i++) {
    if (buf[i] === sepByte) {
      parts.push(buf.subarray(start, i));
      start = i + 1;
    }
  }
  parts.push(buf.subarray(start));
  return parts;
}

function bytesEqual(a, b) {
  if (a.length !== b.length) return false;
  for (let i = 0; i < a.length; i++) {
    if (a[i] !== b[i]) return false;
  }
  return true;
}

function syntaxCheckHtmlScripts(html, name) {
  const re = /<script(?![^>]*\bsrc=)[^>]*>([\s\S]*?)<\/script>/gi;
  let match;
  let count = 0;
  while ((match = re.exec(html)) !== null) {
    count++;
    try {
      new vm.Script(match[1], { filename: `${name}#script-${count}` });
    } catch (err) {
      fail(`JS syntax error in ${name} script #${count}: ${err.message}`);
    }
  }
  expect(count > 0, `${name} has no inline <script> blocks`);
}

const rawInc = await readFile(join(root, "src", "config_page.inc"), "utf8");
const mockHtml = await readFile(join(root, "web", "hotspot-mock.html"), "utf8");
const keysJs = await readFile(join(root, "web", "chord_keys.js"), "utf8");

// 1. Check JS syntax across generated files and PROGMEM HTML
new vm.Script(keysJs, { filename: "web/chord_keys.js" });
syntaxCheckHtmlScripts(rawInc, "src/config_page.inc");
syntaxCheckHtmlScripts(mockHtml, "web/hotspot-mock.html");

// 2. Check HTML & CSS modern-web-guidance invariants
for (const snippet of [
  '<link rel="icon" href="data:,">',
  '<dialog id="confirm-dialog" aria-labelledby="confirm-title">',
  "<search ",
  "overscroll-behavior: contain",
  ":is(:user-invalid, .user-invalid-fallback)",
  "enqueueApi(",
]) {
  expect(rawInc.includes(snippet), `config_page.inc missing required snippet: ${snippet}`);
  expect(mockHtml.includes(snippet), `hotspot-mock.html missing required snippet: ${snippet}`);
}
expect(!rawInc.includes("window.confirm("), "config_page.inc must not use window.confirm");
expect(mockHtml.includes('id="mock-bar"'), "hotspot-mock.html missing simulator bar");

// 3. Evaluate recipe analyzer from config_page.inc against test/recipe_vectors.tsv
const generatedBlock = between(
  rawInc,
  "/* @generated-keys */",
  "/* @end-generated-keys */",
  "generated-keys",
);
const analyzerBlock = between(
  rawInc,
  "/* @recipe-analyzer-start */",
  "/* @recipe-analyzer-end */",
  "recipe-analyzer",
);

const sandbox = { TextEncoder, Uint8Array };
vm.createContext(sandbox);
vm.runInContext(
  `${generatedBlock}\n${analyzerBlock}\nglobalThis.runBytes = analyzeRecipeBytes;\nglobalThis.runText = analyzeRecipe;`,
  sandbox,
);

const rawVectors = await readFile(join(root, "test", "recipe_vectors.tsv"));
let vecBuf = rawVectors;
if (vecBuf.length >= 3 && vecBuf[0] === 0xef && vecBuf[1] === 0xbb && vecBuf[2] === 0xbf) {
  vecBuf = vecBuf.subarray(3);
}

const lines = splitBytes(vecBuf, 0x0a);
let checked = 0;
for (let lineIdx = 0; lineIdx < lines.length; lineIdx++) {
  let line = lines[lineIdx];
  if (line.length > 0 && line[line.length - 1] === 0x0d) {
    line = line.subarray(0, line.length - 1);
  }
  if (line.length === 0 || line[0] === 0x23) continue;
  const cols = splitBytes(line, 0x09);
  expect(cols.length === 6, `recipe_vectors.tsv:${lineIdx + 1}: expected 6 fields`);
  const caseName = cols[0].toString("utf8");
  const recipeBytes = unescapeVector(cols[1]);
  const wantFailed = cols[2].toString("ascii") === "1";
  const wantOverflow = cols[3].toString("ascii") === "1";
  const wantEvents = cols[4].length === 0 ? 0 : splitBytes(cols[4], 0x3b).length;
  const wantSkips =
    cols[5].length === 0
      ? []
      : splitBytes(cols[5], 0x3b).map((piece) => {
          const p = splitBytes(piece, 0x3a, 3);
          return {
            length: Number.parseInt(p[0].toString("ascii"), 10),
            tooLong: p[1].toString("ascii") === "1",
            textBytes: unescapeVector(p[2]),
          };
        });

  const got = sandbox.runBytes(recipeBytes);
  const where = `recipe_vectors.tsv:${lineIdx + 1} (${caseName})`;
  expect(got.failed === wantFailed, `${where}: failed got ${got.failed} want ${wantFailed}`);
  expect(
    got.overflowSkips === wantOverflow,
    `${where}: overflow got ${got.overflowSkips} want ${wantOverflow}`,
  );
  expect(got.events === wantEvents, `${where}: events got ${got.events} want ${wantEvents}`);
  expect(
    got.skips.length === wantSkips.length,
    `${where}: skips len got ${got.skips.length} want ${wantSkips.length}`,
  );
  for (let s = 0; s < wantSkips.length; s++) {
    expect(got.skips[s].length === wantSkips[s].length, `${where}: skip[${s}].length`);
    expect(got.skips[s].tooLong === wantSkips[s].tooLong, `${where}: skip[${s}].tooLong`);
    expect(
      bytesEqual(got.skips[s].textBytes, wantSkips[s].textBytes),
      `${where}: skip[${s}].textBytes`,
    );
  }
  if (!wantOverflow) {
    expect(got.skipTotal === wantSkips.length, `${where}: skipTotal`);
  }
  checked++;
}

// 4. Verify case-typo helper hint ("space" vs "Space")
const lowerSpace = sandbox.runText("space");
expect(lowerSpace.caseHints.length === 1, "expected lowercase 'space' hint");
const upperSpace = sandbox.runText("Space");
expect(upperSpace.caseHints.length === 0 && upperSpace.parts[0] === "功能鍵 Space", "Space named key");

console.log(`config page js ok (${checked} recipe vectors + syntax verified)`);
