// Runs the Android Gradle build with the toolchain found automatically, so no system-wide
// JAVA_HOME / ANDROID_HOME is required. Lookup order:
//   JDK: $JAVA_HOME, then ~/Android/jdk-21*      SDK: $ANDROID_HOME, then ~/Android/sdk
// Usage: node scripts/gradle.ts assembleDebug
import { spawnSync } from "node:child_process";
import { existsSync, readdirSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

const base = join(homedir(), "Android");
const javaExe = process.platform === "win32" ? "java.exe" : "java";

function findJdk(): string | undefined {
  const env = process.env.JAVA_HOME;
  if (env && existsSync(join(env, "bin", javaExe))) return env;
  if (!existsSync(base)) return undefined;
  const dir = readdirSync(base)
    .filter((d) => /^jdk-21/.test(d))
    .sort()
    .at(-1);
  return dir ? join(base, dir) : undefined;
}

function findSdk(): string | undefined {
  for (const p of [process.env.ANDROID_HOME, process.env.ANDROID_SDK_ROOT, join(base, "sdk")]) {
    if (p && existsSync(join(p, "platforms"))) return p;
  }
  return undefined;
}

const jdk = findJdk();
const sdk = findSdk();
if (!jdk || !sdk) {
  console.error(
    `Android toolchain not found.\n  JDK 21: ${jdk ?? "missing (set JAVA_HOME or unpack to ~/Android/jdk-21...)"}\n` +
      `  SDK:    ${sdk ?? "missing (set ANDROID_HOME or install to ~/Android/sdk)"}`,
  );
  process.exit(1);
}

const android = fileURLToPath(new URL("../android/", import.meta.url));
// Gradle reads the SDK path from here; the file is gitignored and machine-specific.
writeFileSync(join(android, "local.properties"), `sdk.dir=${sdk.replaceAll("\\", "\\\\")}\n`);

// Full path: cmd.exe does not always search the working directory (NoDefaultCurrentDirectoryInExePath).
// Quoted because shell: true passes it through cmd.exe and the path may contain spaces.
const gradlew = process.platform === "win32" ? `"${join(android, "gradlew.bat")}"` : "./gradlew";
const r = spawnSync(gradlew, process.argv.slice(2), {
  cwd: android,
  stdio: "inherit",
  shell: process.platform === "win32",
  env: {
    ...process.env,
    JAVA_HOME: jdk,
    ANDROID_HOME: sdk,
    PATH: `${join(jdk, "bin")}${process.platform === "win32" ? ";" : ":"}${process.env.PATH}`,
  },
});
process.exit(r.status ?? 1);
