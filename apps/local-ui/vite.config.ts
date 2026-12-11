import { svelte } from "@sveltejs/vite-plugin-svelte";
import { defineConfig, type Plugin } from "vite";

// One UI source, three targets (see docs/decisions.md 019):
//   device (default) -> dist/      served by the ESP32 (plain HTTP, same-origin WebSocket)
//   pwa              -> dist-pwa/  hosted over HTTPS, installable, Bluetooth only
//   app              -> dist-app/  bundled into the Capacitor Android app
type Target = "device" | "pwa" | "app";

const pwaHead: Plugin = {
  name: "pwa-head",
  transformIndexHtml: () => [
    { tag: "link", attrs: { rel: "manifest", href: "/manifest.webmanifest" }, injectTo: "head" },
    {
      tag: "link",
      attrs: { rel: "apple-touch-icon", href: "/icons/icon-192.png" },
      injectTo: "head",
    },
  ],
};

export default defineConfig(({ mode }) => {
  const target: Target = mode === "pwa" || mode === "app" ? mode : "device";
  return {
    plugins: [svelte(), ...(target === "pwa" ? [pwaHead] : [])],
    // Constant-folded, so code for other targets is removed from each bundle.
    define: { __TARGET__: JSON.stringify(target) },
    // The device build must stay tiny: no static files beyond index.html.
    publicDir: target === "pwa" ? "pwa-public" : false,
    // Capacitor loads files from the app bundle, so asset URLs must be relative.
    base: target === "app" ? "./" : "/",
    build: {
      outDir: { device: "dist", pwa: "dist-pwa", app: "dist-app" }[target],
      emptyOutDir: true,
      target: "es2022",
      // One JS + one CSS file: the device build inlines both into a single flash blob.
      cssCodeSplit: false,
      modulePreload: false,
      assetsInlineLimit: 8192,
      rollupOptions: { output: { inlineDynamicImports: true } },
    },
    server: {
      // `pnpm mock` runs a fake device on :8787.
      proxy: { "/ws": { target: "ws://localhost:8787", ws: true } },
    },
  };
});
