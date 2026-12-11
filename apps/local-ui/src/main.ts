import { mount } from "svelte";
import App from "./App.svelte";
import "./app.css";
// Applies the saved theme before the first render, so there is no flash of the default.
import "./lib/theme.svelte";

const target = document.getElementById("app");
if (!target) throw new Error("#app missing");
mount(App, { target });

// Offline support for the installable PWA only. The device page is always served fresh by
// the tracker, and the Android app ships its files inside the APK.
if (__TARGET__ === "pwa" && "serviceWorker" in navigator) {
  window.addEventListener("load", () => {
    void navigator.serviceWorker.register("/sw.js");
  });
}
