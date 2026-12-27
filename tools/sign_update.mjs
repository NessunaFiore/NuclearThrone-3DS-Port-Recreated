// Signs a release so that the in-app Update button accepts it. The private key stays in your user folder.
//   node tools/sign_update.mjs keygen
//       once: makes the key pair and writes the public key to include/nt_update_key.h (then rebuild).
//   node tools/sign_update.mjs sign 5.0 nt3ds_runtime.cia
//       writes the signed manifest into server/worker.js (then deploy the Worker).
import { createHash, createPrivateKey, createPublicKey, generateKeyPairSync, sign } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const KEY = process.env.NT3DS_UPDATE_KEY ?? join(homedir(), ".nt3ds", "update-key.pem");
const OUT_ROOT = process.env.NT3DS_UPDATE_ROOT ?? ROOT; // tests write elsewhere
const die = (m) => { console.error(m); process.exit(1); };
const rawPublic = (pem) => createPublicKey(pem).export({ type: "spki", format: "der" }).subarray(-32);

const [command, version, cia] = process.argv.slice(2);
if (command === "keygen") {
  if (existsSync(KEY)) die(`Ya existe una clave en ${KEY}: no la piso (perderla impide actualizar).`);
  const pem = generateKeyPairSync("ed25519").privateKey.export({ type: "pkcs8", format: "pem" });
  mkdirSync(dirname(KEY), { recursive: true });
  writeFileSync(KEY, pem, { mode: 0o600 });
  const header = join(OUT_ROOT, "include", "nt_update_key.h");
  writeFileSync(header, `/* Ed25519 public key of the releases, written by tools/sign_update.mjs keygen.
   The private key never enters the project. */
#define NT_UPDATE_PUBLIC_KEY {${[...rawPublic(pem)].join(", ")}}
`);
  console.log(`Clave privada: ${KEY}\nGuarda una copia fuera del PC. Clave publica escrita: vuelve a compilar.`);
} else if (command === "sign") {
  const m = /^(\d+)\.(\d{1,2})$/.exec(version ?? "");
  if (!m || !cia) die("Uso: node tools/sign_update.mjs sign 5.0 nt3ds_runtime.cia");
  if (!existsSync(KEY)) die("No hay clave: ejecuta primero keygen.");
  const code = Number(m[1]) * 100 + Number(m[2]);
  const data = readFileSync(cia);
  const manifest = `version=${code}\ncia=${data.length} ${createHash("sha256").update(data).digest("hex")}\n`;
  const sig = sign(null, Buffer.from(manifest), createPrivateKey(readFileSync(KEY))).toString("hex");
  const worker = join(OUT_ROOT, "server", "worker.js");
  const text = readFileSync(worker, "utf8");
  const block = /const UPDATE_MANIFEST = .*;\r?\nconst UPDATE_SIG = .*;/;
  if (!block.test(text)) die("No encuentro UPDATE_MANIFEST en worker.js");
  writeFileSync(worker, text.replace(block, () =>
    `const UPDATE_MANIFEST = ${JSON.stringify(manifest)};\nconst UPDATE_SIG = "${sig}";`));
  console.log(`Firmada la ${m[1]}.${m[2]} (${data.length} bytes). Publica el release "V${m[1]}${m[2] === "0" ? "" : "." + m[2]}" y despliega el worker.`);
} else die("Comandos: keygen | sign <version> <cia>");
