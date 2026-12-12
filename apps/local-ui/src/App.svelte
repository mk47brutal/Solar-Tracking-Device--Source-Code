<script lang="ts">
// Application shell. Admins get a sidebar (desktop), an icon rail (tablet) or a bottom bar
// (phone) with four pages; viewers get one page with voltage and coordinates.
import AdminLogin from "./lib/AdminLogin.svelte";
import Connect from "./lib/Connect.svelte";
import DeviceView from "./lib/DeviceView.svelte";
import { ago, clock } from "./lib/format";
import Icon, { type IconName } from "./lib/Icon.svelte";
import Logo from "./lib/Logo.svelte";
import Overview from "./lib/Overview.svelte";
import { session } from "./lib/session.svelte";
import Telemetry from "./lib/Telemetry.svelte";
import Themes from "./lib/Themes.svelte";
import TrackerView from "./lib/TrackerView.svelte";
import ViewerHome from "./lib/ViewerHome.svelte";

// The product site exists only in the hosted build. The condition is constant-folded, so the
// device and app bundles drop this import (and the site's font) entirely.
const landing = __TARGET__ === "pwa" ? import("./site/Landing.svelte") : undefined;

const STALE_MS = 3000;
let now = $state(Date.now());
let showLogin = $state(false);

$effect(() => {
  const t = setInterval(() => (now = Date.now()), 1000);
  return () => clearInterval(t);
});

type Page = "overview" | "tracker" | "telemetry" | "device" | "themes";
const PAGES: { id: Page; label: string; icon: IconName; sub: string }[] = [
  { id: "overview", label: "Overview", icon: "overview", sub: "System state at a glance" },
  { id: "tracker", label: "Tracker", icon: "tracker", sub: "Position, light and manual control" },
  {
    id: "telemetry",
    label: "Telemetry",
    icon: "telemetry",
    sub: "Live readings and recent trends",
  },
  { id: "device", label: "Device", icon: "device", sub: "Network, location and session" },
  { id: "themes", label: "Themes", icon: "palette", sub: "Colours and style for this device" },
];
/** Viewers have no sidebar; this swaps their page for the theme picker. */
let viewerThemes = $state(false);
let page = $state<Page>("overview");
let current = $derived(PAGES.find((p) => p.id === page) ?? { label: "", sub: "" });

let lost = $derived(session.phase === "lost");
let stale = $derived(
  lost ||
    (session.phase === "connected" &&
      session.lastTelemetryAt > 0 &&
      now - session.lastTelemetryAt > STALE_MS),
);
let admin = $derived(session.role === "admin" && (session.phase === "connected" || lost));
let showConnect = $derived(
  (session.phase === "idle" || session.phase === "connecting") && !session.loggingIn,
);
let link = $derived(session.via === "ble" ? "Bluetooth" : "Wi-Fi");
</script>

{#if showConnect && landing}
  {#await landing then { default: Landing }}<Landing />{/await}
{:else if showConnect}
  <Connect />
{:else}
  <div class="shell" class:admin>
    {#if admin}
      <aside>
        <div class="brand">
          <span class="mark"><Logo size={30} /></span>
          <span class="brand-text wordmark">Solvane</span>
        </div>
        <nav aria-label="Pages">
          {#each PAGES as p (p.id)}
            <button
              class="nav-item"
              aria-current={page === p.id ? "page" : undefined}
              title={p.label}
              onclick={() => (page = p.id)}
            >
              <Icon name={p.icon} /><span>{p.label}</span>
            </button>
          {/each}
        </nav>
        <div class="aside-foot">
          <span class="role">Admin</span>
          <button class="ghost small" title="Log out" onclick={() => session.logout()}>
            <Icon name="logout" size={16} /><span>Log out</span>
          </button>
        </div>
      </aside>
    {/if}

    <div class="main">
      <header>
        <div class="heading">
          {#if !admin}<span class="mark"><Logo size={34} /></span>{/if}
          <div>
            <h1>{admin ? current.label : viewerThemes ? "Themes" : "Solvane"}</h1>
            <span class="meta">{admin ? current.sub : viewerThemes ? "Colours and style" : "Live view"}</span>
          </div>
        </div>
        <div class="conn">
          <div class="pill" class:lost class:stale={stale && !lost} role="status">
            <span class="dot {lost ? 'bad' : stale ? 'warn' : 'ok'}"></span>
            <span>{lost ? "Disconnected" : stale ? "No data" : "Connected"}</span>
            <span class="via">· {link}</span>
          </div>
          <span class="meta updated">
            {#if session.lastTelemetryAt === 0}Waiting for data
            {:else if lost}Last data {clock(session.lastTelemetryAt)}
            {:else}Updated {ago(now - session.lastTelemetryAt)}{/if}
          </span>
          {#if !admin}
            <button
              class="secondary small icon-btn"
              aria-pressed={viewerThemes}
              title="Themes"
              onclick={() => (viewerThemes = !viewerThemes)}
            >
              <Icon name="palette" size={15} /><span>Theme</span>
            </button>
          {/if}
          {#if !admin && !lost}
            <button class="secondary small" onclick={() => (showLogin = true)}>
              <Icon name="lock" size={15} /> Admin
            </button>
          {/if}
        </div>
      </header>

      {#if stale}
        <div class="banner" class:lost role="alert">
          <span>
            {#if lost}
              <strong>Tracker disconnected.</strong> Motion stopped. Values shown are from {clock(
                session.lastTelemetryAt,
              )}.
            {:else}
              <strong>No data for {ago(now - session.lastTelemetryAt).replace(" ago", "")}.</strong>
              Values shown may be out of date.
            {/if}
          </span>
          {#if lost}
            <button class="small" onclick={() => session.reconnect()}>
              <Icon name="refresh" size={15} /> Reconnect
            </button>
          {/if}
        </div>
      {/if}

      <main>
        {#if !admin && viewerThemes}
          <Themes />
        {:else if !admin}
          <ViewerHome {stale} />
        {:else if page === "overview"}
          <Overview {stale} />
        {:else if page === "tracker"}
          <TrackerView {stale} {now} />
        {:else if page === "telemetry"}
          <Telemetry {stale} />
        {:else if page === "device"}
          <DeviceView {stale} />
        {:else}
          <Themes />
        {/if}
      </main>
    </div>
  </div>
{/if}
{#if showLogin}<AdminLogin onclose={() => (showLogin = false)} />{/if}

<style>
  .shell {
    min-height: 100dvh;
  }
  .shell.admin {
    display: grid;
    grid-template-columns: 236px minmax(0, 1fr);
  }

  /* Sidebar */
  aside {
    position: sticky;
    top: 0;
    height: 100dvh;
    display: flex;
    flex-direction: column;
    gap: 6px;
    padding: 22px 14px 16px;
    box-sizing: border-box;
    background: var(--surface);
    border-right: 1px solid var(--line);
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 0 8px 20px;
    font-weight: 600;
    letter-spacing: -0.01em;
  }
  .mark {
    display: grid;
    place-items: center;
    color: var(--text);
    flex: none;
  }
  nav {
    display: flex;
    flex-direction: column;
    gap: 2px;
  }
  .nav-item {
    display: flex;
    align-items: center;
    gap: 12px;
    min-height: 40px;
    padding: 0 12px;
    background: transparent;
    color: var(--muted);
    font-weight: 500;
    text-align: left;
  }
  .nav-item:hover:not(:disabled) {
    background: var(--surface-2);
    color: var(--text);
  }
  .nav-item[aria-current="page"] {
    background: var(--accent-soft);
    color: var(--accent-ink);
    font-weight: 600;
  }
  .aside-foot {
    margin-top: auto;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 12px 4px 0 10px;
    border-top: 1px solid var(--line);
  }
  .role {
    font-size: 0.8rem;
    color: var(--muted);
  }
  .aside-foot button {
    display: flex;
    align-items: center;
    gap: 6px;
  }

  /* Top bar */
  .main {
    min-width: 0;
    display: flex;
    flex-direction: column;
  }
  header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 16px;
    flex-wrap: wrap;
    padding: 22px 32px 18px;
  }
  .heading {
    display: flex;
    align-items: center;
    gap: 12px;
  }
  h1 {
    font-size: 1.4rem;
  }
  .conn {
    display: flex;
    align-items: center;
    gap: 14px;
  }
  .pill {
    display: flex;
    align-items: center;
    gap: 8px;
    height: 32px;
    padding: 0 12px;
    border-radius: 999px;
    background: var(--surface);
    border: 1px solid var(--line);
    font-size: 0.84rem;
    font-weight: 500;
    transition:
      background 200ms,
      color 200ms;
  }
  .pill.stale {
    background: var(--amber-soft);
    color: var(--amber);
    border-color: transparent;
  }
  .pill.lost {
    background: var(--red-soft);
    color: var(--red);
    border-color: transparent;
  }
  .via {
    color: var(--faint);
    font-weight: 400;
  }
  .conn button {
    display: flex;
    align-items: center;
    gap: 6px;
  }

  .banner {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    margin: 0 32px 16px;
    padding: 10px 12px 10px 16px;
    border-radius: var(--radius-sm);
    background: var(--amber-soft);
    color: var(--amber);
    font-size: 0.88rem;
  }
  .banner.lost {
    background: var(--red-soft);
    color: var(--red);
  }
  .banner button {
    display: flex;
    align-items: center;
    gap: 6px;
    flex: none;
  }

  main {
    padding: 0 32px 40px;
  }

  /* Tablet: icon rail. */
  @media (max-width: 959px) {
    .shell.admin {
      grid-template-columns: 72px minmax(0, 1fr);
    }
    aside {
      padding: 18px 10px 14px;
      align-items: center;
    }
    .brand {
      padding: 0 0 18px;
    }
    .brand-text,
    .nav-item span,
    .aside-foot span {
      display: none;
    }
    .nav-item {
      justify-content: center;
      width: 48px;
      min-height: 46px;
      padding: 0;
    }
    .aside-foot {
      padding: 12px 0 0;
    }
    header {
      padding: 18px 24px 14px;
    }
    .banner {
      margin: 0 24px 14px;
    }
    main {
      padding: 0 24px 32px;
    }
  }

  /* Phone: bottom navigation, stacked content. */
  @media (max-width: 639px) {
    .shell.admin {
      display: block;
    }
    aside {
      position: fixed;
      inset: auto 0 0;
      height: auto;
      z-index: 10;
      flex-direction: row;
      padding: 6px 8px max(6px, env(safe-area-inset-bottom));
      border-right: none;
      border-top: 1px solid var(--line);
      background: color-mix(in srgb, var(--surface) 92%, transparent);
      backdrop-filter: blur(12px);
    }
    .brand,
    .aside-foot {
      display: none;
    }
    nav {
      flex-direction: row;
      justify-content: space-around;
      width: 100%;
    }
    .nav-item {
      flex-direction: column;
      gap: 2px;
      width: auto;
      flex: 1;
      min-height: 52px;
      font-size: 0.7rem;
      border-radius: 12px;
    }
    .nav-item span {
      display: block;
    }
    .nav-item[aria-current="page"] {
      background: transparent;
    }
    header {
      padding: max(16px, env(safe-area-inset-top)) 16px 12px;
      gap: 10px;
    }
    h1 {
      font-size: 1.25rem;
    }
    .heading .meta,
    .icon-btn span,
    .via {
      display: none;
    }
    .banner {
      margin: 0 16px 12px;
    }
    main {
      padding: 0 16px 24px;
    }
    .admin main {
      padding-bottom: calc(84px + env(safe-area-inset-bottom));
    }
  }
</style>
