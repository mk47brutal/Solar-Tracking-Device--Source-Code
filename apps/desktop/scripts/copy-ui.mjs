// Copies the built device dashboard (gzipped page + CSP) into ui/ for the server to serve.
import { copyFileSync, existsSync, mkdirSync } from "node:fs";

const src = new URL("../../local-ui/dist-firmware/", import.meta.url);
const dst = new URL("../ui/", import.meta.url);
for (const f of ["index.html.gz", "csp.txt"]) {
  if (!existsSync(new URL(f, src))) {
    console.error(`missing ${f}: run pnpm --filter @solar/local-ui build:device first`);
    process.exit(1);
  }
}
mkdirSync(dst, { recursive: true });
for (const f of ["index.html.gz", "csp.txt"]) copyFileSync(new URL(f, src), new URL(f, dst));
console.log("desktop: dashboard copied to ui/");
