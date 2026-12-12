<script lang="ts">
// Product site for the hosted (pwa) build only. App.svelte loads it with a dynamic import that
// is constant-folded away in the device and app builds, so neither this file nor its font ships
// to the tracker's flash. The Connect section at the bottom is the real connect screen.
import "@fontsource-variable/outfit";
import Logo from "../lib/Logo.svelte";
import { canBluetooth, isValidHost, savedHost, trackerPageUrl } from "../lib/platform";
import { session } from "../lib/session.svelte";

// Site colour themes. Each one is a set of tokens in the <style> block below, switched with
// data-palette on .site. The choice is kept on this device only.
const PALETTES = [
  { id: "blue", name: "Blue", note: "Deep navy, bright blue", swatch: ["#02050c", "#2563eb"] },
  { id: "lime", name: "Lime", note: "Black and off-white, lime", swatch: ["#090b09", "#c6f43a"] },
  { id: "slate", name: "Slate", note: "Cool slate, sky blue", swatch: ["#020617", "#38bdf8"] },
  { id: "stone", name: "Stone", note: "Warm stone, amber", swatch: ["#0c0a09", "#f59e0b"] },
] as const;
type PaletteId = (typeof PALETTES)[number]["id"];
const PALETTE_KEY = "solvane-site-palette";

function storedPalette(): PaletteId {
  try {
    const v = localStorage.getItem(PALETTE_KEY);
    return PALETTES.find((p) => p.id === v)?.id ?? "blue";
  } catch {
    return "blue";
  }
}

let palette = $state<PaletteId>(storedPalette());
let menuOpen = $state(false);
let themeButton = $state<HTMLButtonElement>();

function choose(id: PaletteId) {
  palette = id;
  menuOpen = false;
  themeButton?.focus();
  try {
    localStorage.setItem(PALETTE_KEY, id);
  } catch {
    // storage unavailable: the theme still applies until the page closes
  }
}

function onWindowClick(e: MouseEvent) {
  if (menuOpen && !(e.target as Element).closest(".theme")) menuOpen = false;
}

function onWindowKey(e: KeyboardEvent) {
  if (menuOpen && e.key === "Escape") {
    menuOpen = false;
    themeButton?.focus();
  }
}

// Motion. Everything below is skipped for people who ask their system for reduced motion.
const calm =
  typeof matchMedia === "function" && matchMedia("(prefers-reduced-motion: reduce)").matches;

/** Fades an element up the first time it scrolls into view. Without JS it simply shows. */
function reveal(node: HTMLElement) {
  if (calm || typeof IntersectionObserver === "undefined") return;
  node.classList.add("rv");
  const io = new IntersectionObserver(
    ([entry]) => {
      if (entry?.isIntersecting) {
        node.classList.add("in");
        io.disconnect();
      }
    },
    { rootMargin: "0px 0px -8% 0px" },
  );
  io.observe(node);
  return { destroy: () => io.disconnect() };
}

/** Feeds the page's scroll position to CSS so the hero spheres drift at their own pace. */
function parallax(node: HTMLElement) {
  if (calm) return;
  let frame = 0;
  const update = () => {
    frame = 0;
    // Only while the hero is on screen; past it the spheres are out of view anyway.
    if (scrollY < innerHeight * 1.5) node.style.setProperty("--sy", String(scrollY));
  };
  const onScroll = () => {
    if (!frame) frame = requestAnimationFrame(update);
  };
  addEventListener("scroll", onScroll, { passive: true });
  return {
    destroy() {
      removeEventListener("scroll", onScroll);
      cancelAnimationFrame(frame);
    },
  };
}

let host = $state(savedHost());
let hostOk = $derived(isValidHost(host));
let busy = $derived(session.phase === "connecting");

function openByAddress(e?: SubmitEvent) {
  e?.preventDefault();
  if (!hostOk) return;
  // Top-level navigation to http:// is allowed from an HTTPS page; ws:// from it is not.
  window.location.assign(trackerPageUrl(host));
}

const NAV = [
  { href: "#features", label: "Features" },
  { href: "#how", label: "How it works" },
  { href: "#ways", label: "Ways to connect" },
  { href: "#hardware", label: "Hardware" },
];

const STRIP = [
  "ESP32",
  "Web Bluetooth",
  "Pan & tilt servos",
  "4 × LDR",
  "MPU6050",
  "MessagePack",
  "FreeRTOS",
  "Svelte 5",
  "PlatformIO",
  "Capacitor",
  "WebSocket",
  "Installable web app",
];

const FEATURES = [
  { name: "Auto", note: "Turns toward the brightest sky on its own" },
  { name: "Manual", note: "Drive the panel with an on-screen joystick" },
  { name: "Live data", note: "Voltage, current and angles, twice a second" },
  { name: "Failsafe", note: "Stops within a second if the link drops" },
];

// A real sequence: one pass of the tracker's control loop, in order.
const STEPS = [
  {
    name: "Sense",
    text: "Four light sensors in a 2 × 2 cross, split by a small divider, read the sky.",
  },
  {
    name: "Compare",
    text: "Fifty times a second it weighs left against right and top against bottom, ignoring gaps under 6%.",
  },
  {
    name: "Turn",
    text: "Pan and tilt servos move within 0–180°: 15°/s on auto, up to 60°/s by joystick.",
  },
  {
    name: "Report",
    text: "Voltage, current, angles and light readings reach every open screen twice a second.",
  },
  {
    name: "Hold",
    text: "No command for one second and motion stops. Letting go of the stick holds position.",
  },
];

const WAYS = [
  {
    kind: "ble",
    name: "Bluetooth",
    where: "Chrome or Edge on Windows, Mac, Android and Chromebook",
    text: "Pair straight from this page. No Wi-Fi or router needed, just stay within a few metres.",
  },
  {
    kind: "ip",
    name: "Wi-Fi by address",
    where: "Any browser, iPhone and iPad included",
    text: "Join the tracker's Wi-Fi, or your own network, and open its dashboard by IP address.",
  },
  {
    kind: "app",
    name: "Android app",
    where: "Phones where the browser can't pair",
    text: "The same dashboard as a native app, with Bluetooth and Wi-Fi built in.",
  },
];

const HARDWARE = [
  { group: "Controller", items: ["ESP32 DevKit", "FreeRTOS tasks", "PlatformIO"] },
  {
    group: "Sensing",
    items: ["4 × LDR", "MPU6050 tilt sensor", "Panel voltage divider", "Current-sense amp"],
  },
  { group: "Motion", items: ["Pan servo", "Tilt servo", "Separate 5 V supply"] },
  {
    group: "Links",
    items: ["Bluetooth LE", "Wi-Fi access point", "WebSocket", "MessagePack frames"],
  },
  {
    group: "Screens",
    items: ["Web dashboard", "Installable web app", "Windows app", "Android app"],
  },
];
</script>

<svelte:window onclick={onWindowClick} onkeydown={onWindowKey} />

<div class="site" data-palette={palette}>
  <header class="nav">
    <div class="wrap nav-in">
      <a class="brand" href="#top" aria-label="Solvane, back to top">
        <Logo size={26} /><span>Solvane</span>
      </a>
      <nav aria-label="Sections">
        {#each NAV as n (n.href)}<a href={n.href}>{n.label}</a>{/each}
      </nav>
      <div class="theme">
        <button
          bind:this={themeButton}
          class="theme-btn"
          aria-haspopup="true"
          aria-expanded={menuOpen}
          aria-controls="theme-menu"
          onclick={() => (menuOpen = !menuOpen)}
        >
          <span class="dots" aria-hidden="true"><i></i><i></i></span>
          Theme
        </button>
        {#if menuOpen}
          <div id="theme-menu" class="menu" role="radiogroup" aria-label="Site theme">
            {#each PALETTES as p (p.id)}
              <button
                role="radio"
                aria-checked={palette === p.id}
                class="opt"
                onclick={() => choose(p.id)}
              >
                <svg class="sw" viewBox="0 0 28 28" aria-hidden="true">
                  <circle cx="14" cy="14" r="13" fill={p.swatch[0]} />
                  <circle cx="18" cy="10" r="6" fill={p.swatch[1]} />
                </svg>
                <span class="opt-txt"><b>{p.name}</b><small>{p.note}</small></span>
              </button>
            {/each}
          </div>
        {/if}
      </div>
      <a class="pill-link" href="#connect">Connect</a>
    </div>
  </header>

  <main id="top">
    <!-- Hero -->
    <section class="hero dark" use:parallax>
      <div class="orb orb-sun" aria-hidden="true"><div class="sun"></div></div>
      <div class="orb orb-moon" aria-hidden="true"><div class="moon"></div></div>
      <div class="wrap">
        <p class="kicker">Two-axis solar tracker · ESP32</p>
        <h1>Senses, steers &amp; follows the&nbsp;sun.</h1>
        <p class="lede">
          Solvane keeps a solar panel facing the brightest part of the sky. Watch it work, or take
          the controls, right from this page over Bluetooth or Wi-Fi.
        </p>
        <div class="cta">
          <a class="btn lime" href="#connect">Connect a tracker</a>
          <a class="btn ghost" href="#how">How it works</a>
        </div>

        <div class="panels">
          <figure class="panel" aria-label="Four light sensors steering toward the light">
            <svg viewBox="0 0 220 150" aria-hidden="true">
              <line class="dim" x1="110" y1="18" x2="110" y2="132" />
              <line class="dim" x1="38" y1="75" x2="182" y2="75" />
              {#each [[70, 42, "TL"], [150, 42, "TR"], [70, 108, "BL"], [150, 108, "BR"]] as [x, y, l] (l)}
                <g class="ldr" class:hot={l === "TR"}>
                  <rect x={Number(x) - 21} y={Number(y) - 12} width="42" height="24" rx="12" />
                  <text x={x} y={Number(y) + 4}>{l}</text>
                </g>
              {/each}
              <g class="seek"><circle r="7" cx="110" cy="75" /></g>
            </svg>
            <figcaption>light sensors · 2 × 2</figcaption>
          </figure>

          <figure class="panel" aria-label="Panel angle within its 0 to 180 degree range">
            <svg viewBox="0 0 220 150" aria-hidden="true">
              <path class="dim" d="M30 120 A80 80 0 0 1 190 120" />
              <path class="track" d="M30 120 A80 80 0 0 1 190 120" pathLength="100" />
              <text class="tick" x="30" y="138">0°</text>
              <text class="tick" x="110" y="28">90°</text>
              <text class="tick" x="190" y="138">180°</text>
              <g class="arm">
                <line x1="110" y1="120" x2="110" y2="56" />
                <rect x="88" y="50" width="44" height="9" rx="2" />
              </g>
              <circle class="hub" cx="110" cy="120" r="9" />
            </svg>
            <figcaption>pan &amp; tilt · 0–180°</figcaption>
          </figure>

          <figure class="panel" aria-label="Power through the day, tracked panel against fixed panel">
            <svg viewBox="0 0 220 150" aria-hidden="true">
              <path class="dim" d="M20 128 H200" />
              <path class="fixed" d="M24 126 C70 124 82 46 110 46 C138 46 150 124 196 126" />
              <path
                class="tracked draw"
                d="M24 126 C34 70 60 34 110 34 C160 34 186 70 196 126"
                pathLength="100"
              />
            </svg>
            <figcaption>power · tracked vs fixed</figcaption>
          </figure>
        </div>
      </div>
    </section>

    <!-- Tag strip -->
    <div class="strip" aria-label="Built with">
      <div class="strip-track">
        {#each [0, 1] as copy (copy)}
          <ul aria-hidden={copy === 1 ? "true" : undefined}>
            {#each STRIP as s, i (s)}<li class:solid={i % 2 === 1}>{s}</li>{/each}
          </ul>
        {/each}
      </div>
    </div>

    <!-- About / features -->
    <section id="features" class="light block">
      <div class="wrap">
        <p class="kicker" use:reveal>About</p>
        <p class="statement" use:reveal>
          Four light sensors compare left with right and top with bottom, two servos turn the
          panel toward the <mark>brighter side</mark>, and a one-second failsafe stops everything
          the moment the link goes quiet.
        </p>
        <ul class="tiles">
          {#each FEATURES as f, i (f.name)}
            <li use:reveal style:--i={i}><h3>{f.name}</h3><p>{f.note}</p></li>
          {/each}
        </ul>
      </div>
    </section>

    <!-- How it works -->
    <section id="how" class="dark block">
      <div class="wrap">
        <p class="kicker" use:reveal>How it works</p>
        <h2 use:reveal>One pass of the loop</h2>
        <ol class="steps">
          {#each STEPS as s, i (s.name)}
            <li use:reveal style:--i={i}>
              <span class="num">{String(i + 1).padStart(2, "0")}</span>
              <h3>{s.name}</h3>
              <p>{s.text}</p>
            </li>
          {/each}
        </ol>
      </div>
    </section>

    <!-- Ways to connect -->
    <section id="ways" class="light block">
      <div class="wrap">
        <p class="kicker" use:reveal>Ways to connect</p>
        <h2 use:reveal>Pick your link</h2>
        <div class="ways">
          {#each WAYS as w, i (w.kind)}
            <article class="way" use:reveal style:--i={i}>
              <div class="art" aria-hidden="true">
                {#if w.kind === "ble"}
                  <svg viewBox="0 0 200 110">
                    <path class="tracked" d="M86 34 L114 56 L100 67 V23 L114 34 L86 56" />
                    <path class="dim" d="M130 32 a28 28 0 0 1 0 46 M142 22 a44 44 0 0 1 0 66" />
                  </svg>
                {:else if w.kind === "ip"}
                  <svg viewBox="0 0 200 110">
                    <path class="dim" d="M64 58 a50 50 0 0 1 72 0 M78 72 a30 30 0 0 1 44 0" />
                    <path class="tracked" d="M44 44 a78 78 0 0 1 112 0" />
                    <circle class="node" cx="100" cy="86" r="8" />
                  </svg>
                {:else}
                  <svg viewBox="0 0 200 110">
                    <rect class="dim" x="78" y="12" width="44" height="86" rx="9" />
                    <path class="tracked" d="M88 68 C96 44 104 44 112 68" />
                    <circle class="node" cx="100" cy="40" r="6" />
                  </svg>
                {/if}
              </div>
              <p class="where">{w.where}</p>
              <h3>{w.name}</h3>
              <p>{w.text}</p>
              {#if w.kind !== "app"}<a href="#connect">Connect this way</a>{/if}
            </article>
          {/each}
        </div>
      </div>
    </section>

    <!-- Hardware -->
    <section id="hardware" class="dark block">
      <div class="wrap">
        <p class="kicker" use:reveal>Hardware</p>
        <h2 use:reveal>What's inside</h2>
        <div class="stack">
          {#each HARDWARE as h, i (h.group)}
            <div class="group" use:reveal style:--i={i}>
              <h3>{h.group}</h3>
              <ul>{#each h.items as it (it)}<li>{it}</li>{/each}</ul>
            </div>
          {/each}
        </div>
      </div>
    </section>

    <!-- Connect -->
    <section id="connect" class="light block">
      <div class="wrap connect">
        <div>
          <p class="kicker" use:reveal>Connect</p>
          <h2 class="big" use:reveal>Connect your tracker.</h2>
          <p class="sub">
            Anyone can watch without a password. Admins sign in from the dashboard to steer.
          </p>
        </div>

        <div class="form" use:reveal style:--i={1}>
          <div class="field">
            <span class="label">Bluetooth</span>
            {#if canBluetooth}
              <button
                class="btn lime wide"
                disabled={busy}
                onclick={() => void session.view("ble")}
              >
                {busy ? "Connecting…" : "Open over Bluetooth"}
              </button>
              <small>Pick “Solvane” from the list your browser shows.</small>
            {:else}
              <p class="unsupported">
                This browser can't use Bluetooth. Use Chrome or Edge on a computer or Android
                phone, or open the tracker by address below.
              </p>
            {/if}
          </div>

          <form class="field" onsubmit={openByAddress}>
            <label class="label" for="site-ip">Tracker IP address</label>
            <div class="row">
              <input
                id="site-ip"
                type="text"
                inputmode="url"
                autocapitalize="none"
                spellcheck="false"
                bind:value={host}
                aria-invalid={!hostOk}
                aria-describedby="site-ip-hint"
              />
              <button class="btn dark-btn" type="submit" disabled={!hostOk}>Open</button>
            </div>
            <small id="site-ip-hint"
              >On the tracker's own Wi-Fi it's 192.168.4.1. On your network, use the address
              your router gave it.</small
            >
          </form>

          {#if session.error}<p class="error" role="alert">{session.error}</p>{/if}
        </div>
      </div>
    </section>
  </main>

  <footer class="dark">
    <div class="wrap foot">
      <span class="brand"><Logo size={20} /><span>Solvane</span></span>
      <span>Solar tracker controller</span>
      <a href="#connect">Open the dashboard</a>
    </div>
  </footer>
</div>

<style>
  .site {
    /* Palette. Every colour on the site comes from these seven values; lighter or fainter
       shades are the same colours at lower opacity, never new hues. */
    --ink: #02050c; /* background: dark sections */
    --on-ink: #dee8fc; /* text */
    --ink-line: #0b1e47; /* border */
    --nav: rgb(2 5 12 / 0.8);
    --panel-top: #060f23; /* raised */
    --panel-bottom: #040a17; /* surface */
    --panel-line: #0b1e47;
    --paper: #040a17; /* surface: alternate sections */
    --paper-ink: #dee8fc;
    --paper-2: #060f23; /* raised: cards, Connect panel */
    --paper-line: #0b1e47;
    --lime: #2563eb; /* accent */
    --lime-hi: #5182ef; /* accent hover */
    --lime-ink: #dee8fc; /* text on accent */
    --accent-soft: #5182ef;
    --accent-mid: #2563eb;
    --accent-dim: #0b1e47;
    --accent-on-light: #5182ef;
    --lede: #dee8fc;
    --fog: rgb(222 232 252 / 0.72);
    --stone: rgb(222 232 252 / 0.66);
    --soft-line: rgb(222 232 252 / 0.22);
    --sun-1: #dee8fc;
    --sun-2: #5182ef;
    --sun-3: #2563eb;
    --sun-4: #0b1e47;
    --sun-5: #02050c;
    --sun-glow: rgb(37 99 235 / 0.28);
    --moon-1: #0b1e47;
    --moon-2: #060f23;
    --moon-3: #02050c;
    font-family: "Outfit Variable", system-ui, sans-serif;
    font-size: 16px;
    line-height: 1.5;
    color: var(--on-ink);
    background: var(--ink);
    -webkit-font-smoothing: antialiased;
    overflow-x: clip;
  }
  /* Other site themes: the same tokens, different values. Blue (above) is the default. */
  .site[data-palette="lime"] {
    --ink: #090b09;
    --on-ink: #f1f2ec;
    --ink-line: #232823;
    --nav: rgb(9 11 9 / 0.72);
    --panel-top: #0f160b;
    --panel-bottom: #0b0f09;
    --panel-line: #1f2a12;
    --paper: #f1f2ec;
    --paper-ink: #090b09;
    --paper-2: #ffffff;
    --paper-line: #e2e4dc;
    --lime: #c6f43a;
    --lime-hi: #d6fa6a;
    --lime-ink: #0d1400;
    --accent-soft: #8fb33a;
    --accent-mid: #56702a;
    --accent-dim: #2c3a1c;
    --accent-on-light: #4f7a00;
    --lede: #c9cec3;
    --fog: #a4ab9f;
    --stone: #60665c;
    --soft-line: rgb(255 255 255 / 0.22);
    --sun-1: #f4ffc7;
    --sun-2: #d7fb5d;
    --sun-3: #8cc21a;
    --sun-4: #2f4a05;
    --sun-5: #121a03;
    --sun-glow: rgb(198 244 58 / 0.18);
    --moon-1: #3f5e0c;
    --moon-2: #1b2a04;
    --moon-3: #0b1002;
  }
  .site[data-palette="slate"] {
    --ink: #020617;
    --on-ink: #f1f5f9;
    --ink-line: #1e293b;
    --nav: rgb(2 6 23 / 0.78);
    --panel-top: #0f172a;
    --panel-bottom: #020617;
    --panel-line: #1e293b;
    --paper: #0f172a;
    --paper-ink: #f1f5f9;
    --paper-2: #1e293b;
    --paper-line: #334155;
    --lime: #38bdf8;
    --lime-hi: #7dd3fc;
    --lime-ink: #03141f;
    --accent-soft: #7dd3fc;
    --accent-mid: #64748b;
    --accent-dim: #334155;
    --accent-on-light: #7dd3fc;
    --lede: #cbd5e1;
    --fog: #94a3b8;
    --stone: #94a3b8;
    --soft-line: rgb(203 213 225 / 0.25);
    --sun-1: #f0f9ff;
    --sun-2: #bae6fd;
    --sun-3: #38bdf8;
    --sun-4: #075985;
    --sun-5: #04111d;
    --sun-glow: rgb(56 189 248 / 0.22);
    --moon-1: #334155;
    --moon-2: #1e293b;
    --moon-3: #020617;
  }
  .site[data-palette="stone"] {
    --ink: #0c0a09;
    --on-ink: #f5f5f4;
    --ink-line: #292524;
    --nav: rgb(12 10 9 / 0.78);
    --panel-top: #1c1917;
    --panel-bottom: #0c0a09;
    --panel-line: #292524;
    --paper: #1c1917;
    --paper-ink: #f5f5f4;
    --paper-2: #292524;
    --paper-line: #44403c;
    --lime: #f59e0b;
    --lime-hi: #fbbf24;
    --lime-ink: #1c1002;
    --accent-soft: #fbbf24;
    --accent-mid: #78716c;
    --accent-dim: #44403c;
    --accent-on-light: #fbbf24;
    --lede: #d6d3d1;
    --fog: #a8a29e;
    --stone: #a8a29e;
    --soft-line: rgb(214 211 209 / 0.25);
    --sun-1: #fffbeb;
    --sun-2: #fde68a;
    --sun-3: #f59e0b;
    --sun-4: #92400e;
    --sun-5: #1c0f05;
    --sun-glow: rgb(245 158 11 / 0.22);
    --moon-1: #44403c;
    --moon-2: #292524;
    --moon-3: #0c0a09;
  }

  /* Theme menu */
  .theme {
    position: relative;
  }
  .theme-btn {
    display: inline-flex;
    align-items: center;
    gap: 8px;
    min-height: 34px;
    padding: 0 14px 0 10px;
    border: 1.5px solid var(--soft-line);
    border-radius: 999px;
    background: transparent;
    color: var(--on-ink);
    font: inherit;
    font-size: 0.85rem;
    font-weight: 600;
    cursor: pointer;
  }
  /* Beats app.css's global button:hover fill (0,2,1); the site's buttons stay outlined. */
  .theme-btn:hover:not(:disabled),
  .theme-btn[aria-expanded="true"] {
    border-color: var(--on-ink);
    background: transparent;
  }
  .dots {
    display: inline-flex;
  }
  .dots i {
    width: 12px;
    height: 12px;
    border-radius: 50%;
    border: 1.5px solid var(--on-ink);
    background: var(--ink);
  }
  .dots i + i {
    margin-left: -5px;
    border-color: var(--lime);
    background: var(--lime);
  }
  .menu {
    position: absolute;
    top: calc(100% + 10px);
    right: 0;
    z-index: 20;
    display: grid;
    gap: 2px;
    box-sizing: border-box;
    width: 260px;
    padding: 6px;
    border: 1px solid var(--ink-line);
    border-radius: 16px;
    background: var(--panel-top);
    box-shadow: 0 18px 40px rgb(0 0 0 / 0.45);
  }
  @media (max-width: 520px) {
    .menu {
      position: fixed;
      top: 70px;
      right: 12px;
      width: min(280px, calc(100vw - 24px));
    }
  }
  .opt {
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 9px 10px;
    border: 1.5px solid transparent;
    border-radius: 11px;
    background: transparent;
    color: var(--on-ink);
    font: inherit;
    text-align: left;
    cursor: pointer;
  }
  .opt:hover {
    background: var(--ink);
  }
  .opt[aria-checked="true"] {
    border-color: var(--lime);
  }
  .sw {
    flex: none;
    width: 28px;
    height: 28px;
  }
  .sw circle:first-child {
    stroke: var(--soft-line);
    stroke-width: 1;
  }
  .opt-txt {
    display: grid;
  }
  .opt-txt b {
    font-size: 0.92rem;
  }
  .opt-txt small {
    color: var(--fog);
    font-size: 0.78rem;
  }

  .wrap {
    max-width: 1180px;
    margin: 0 auto;
    padding: 0 clamp(20px, 5vw, 48px);
  }
  .dark {
    background: var(--ink);
    color: var(--on-ink);
  }
  .light {
    background: var(--paper);
    color: var(--paper-ink);
  }
  .block {
    padding: clamp(72px, 11vw, 128px) 0;
  }
  a {
    color: inherit;
  }
  :focus-visible {
    outline: 2px solid var(--lime);
    outline-offset: 3px;
    border-radius: 6px;
  }
  .light :focus-visible {
    outline-color: var(--paper-ink);
  }
  h1,
  h2,
  h3 {
    margin: 0;
    font-weight: 800;
  }
  .kicker {
    margin: 0 0 14px;
    color: var(--lime);
    font-size: 0.72rem;
    font-weight: 700;
    letter-spacing: 0.14em;
    text-transform: uppercase;
  }
  .light .kicker {
    color: var(--accent-on-light);
  }
  h2 {
    font-size: clamp(2.3rem, 5.4vw, 4rem);
    line-height: 1;
    letter-spacing: -0.035em;
    margin-bottom: clamp(32px, 5vw, 56px);
  }

  /* Nav */
  .nav {
    position: sticky;
    top: 0;
    z-index: 10;
    background: var(--nav);
    backdrop-filter: blur(14px);
    -webkit-backdrop-filter: blur(14px);
    border-bottom: 1px solid var(--ink-line);
  }
  .nav-in {
    display: flex;
    align-items: center;
    gap: 24px;
    height: 64px;
  }
  .brand {
    display: inline-flex;
    align-items: center;
    gap: 9px;
    font-weight: 800;
    letter-spacing: 0.02em;
    text-decoration: none;
    color: var(--lime);
  }
  .brand :global(svg) {
    color: var(--on-ink);
  }
  /* The logo's own green arc and yellow sun take the site palette here. */
  .brand :global(svg g[stroke]) {
    stroke: var(--lime);
  }
  .brand :global(svg circle) {
    fill: var(--lime-hi);
  }
  nav {
    display: flex;
    gap: 26px;
    margin: 0 auto;
    font-size: 0.88rem;
  }
  nav a {
    color: var(--fog);
    text-decoration: none;
  }
  nav a:hover {
    color: var(--on-ink);
  }
  .pill-link {
    padding: 7px 16px;
    border: 1.5px solid var(--lime);
    border-radius: 999px;
    color: var(--lime);
    font-size: 0.85rem;
    font-weight: 600;
    text-decoration: none;
  }
  .pill-link:hover {
    background: var(--lime);
    color: var(--lime-ink);
  }
  @media (max-width: 820px) {
    nav {
      display: none;
    }
    nav + .theme {
      margin-left: auto;
    }
    .nav-in {
      gap: 10px;
    }
  }

  /* Hero */
  .hero {
    position: relative;
    padding: clamp(56px, 9vw, 104px) 0 clamp(56px, 7vw, 88px);
    overflow: hidden;
  }
  .hero .wrap {
    position: relative;
  }
  /* The wrappers take the scroll drift; the spheres inside take the float. */
  .orb {
    position: absolute;
    inset: 0;
    pointer-events: none;
  }
  .orb-sun {
    transform: translate3d(0, calc(var(--sy, 0) * 0.18px), 0);
  }
  .orb-moon {
    transform: translate3d(0, calc(var(--sy, 0) * -0.12px), 0);
  }
  .sun,
  .moon {
    position: absolute;
    border-radius: 50%;
    pointer-events: none;
  }
  .sun {
    animation:
      float-sun 16s ease-in-out infinite,
      glow 6s ease-in-out infinite;
  }
  .moon {
    animation: float-moon 22s ease-in-out infinite;
  }
  @keyframes float-sun {
    0%,
    100% {
      transform: translate(0, 0) scale(1);
    }
    33% {
      transform: translate(-26px, 18px) scale(1.04);
    }
    66% {
      transform: translate(14px, 30px) scale(0.98);
    }
  }
  @keyframes float-moon {
    0%,
    100% {
      transform: translate(0, 0) rotate(0deg);
    }
    50% {
      transform: translate(34px, -28px) rotate(8deg);
    }
  }
  @keyframes glow {
    0%,
    100% {
      box-shadow: 0 0 120px 10px var(--sun-glow);
    }
    50% {
      box-shadow: 0 0 170px 34px var(--sun-glow);
    }
  }
  .sun {
    width: clamp(220px, 30vw, 380px);
    aspect-ratio: 1;
    top: clamp(-90px, -6vw, -40px);
    right: clamp(-120px, -6vw, -40px);
    background: radial-gradient(
      circle at 34% 30%,
      var(--sun-1) 0%,
      var(--sun-2) 18%,
      var(--sun-3) 52%,
      var(--sun-4) 80%,
      var(--sun-5) 100%
    );
    box-shadow: 0 0 120px 10px var(--sun-glow);
  }
  @media (max-width: 640px) {
    .sun {
      width: 150px;
      top: -64px;
      right: -56px;
    }
  }
  .moon {
    width: clamp(260px, 34vw, 440px);
    aspect-ratio: 1;
    left: clamp(-260px, -16vw, -120px);
    top: 34%;
    background: radial-gradient(circle at 70% 35%, var(--moon-1) 0%, var(--moon-2) 48%, var(--moon-3) 78%);
    opacity: 0.85;
  }
  h1 {
    max-width: 11.5ch;
    font-size: clamp(3rem, 9.2vw, 7.4rem);
    line-height: 0.9;
    letter-spacing: -0.045em;
    text-transform: uppercase;
  }
  .lede {
    max-width: 46ch;
    margin: 26px 0 0;
    color: var(--lede);
    font-size: clamp(1rem, 1.4vw, 1.12rem);
  }
  .cta {
    display: flex;
    flex-wrap: wrap;
    gap: 10px;
    margin-top: 28px;
  }
  .btn {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    min-height: 44px;
    padding: 0 22px;
    border: 1.5px solid transparent;
    border-radius: 999px;
    font: inherit;
    font-size: 0.95rem;
    font-weight: 650;
    text-decoration: none;
    cursor: pointer;
  }
  .btn:disabled {
    opacity: 0.45;
    cursor: not-allowed;
  }
  .btn.lime {
    background: var(--lime);
    color: var(--lime-ink);
  }
  .btn.lime:hover:not(:disabled) {
    background: var(--lime-hi);
  }
  .btn.ghost {
    border-color: var(--soft-line);
    color: var(--on-ink);
  }
  .btn.ghost:hover {
    border-color: var(--on-ink);
  }

  .panels {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 14px;
    margin-top: clamp(48px, 7vw, 76px);
  }
  .panel {
    margin: 0;
    padding: 16px 16px 14px;
    border: 1px solid var(--panel-line);
    border-radius: 22px;
    background: linear-gradient(180deg, var(--panel-top), var(--panel-bottom));
  }
  .panel svg {
    display: block;
    width: 100%;
    height: auto;
  }
  figcaption {
    margin-top: 6px;
    color: var(--accent-soft);
    font: 500 0.7rem/1 ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  }
  @media (max-width: 860px) {
    .panels {
      grid-template-columns: 1fr 1fr;
    }
    .panels .panel:last-child {
      display: none;
    }
  }
  @media (max-width: 520px) {
    .panels {
      grid-template-columns: 1fr;
    }
    .panels .panel:nth-child(2) {
      display: none;
    }
  }

  svg :global(.dim) {
    fill: none;
    stroke: var(--accent-dim);
    stroke-width: 1.5;
  }
  svg :global(.tracked) {
    fill: none;
    stroke: var(--lime);
    stroke-width: 3;
    stroke-linecap: round;
    stroke-linejoin: round;
  }
  .fixed {
    fill: none;
    stroke: var(--accent-mid);
    stroke-width: 2;
    stroke-dasharray: 4 5;
  }
  .ldr rect {
    fill: var(--panel-bottom);
    stroke: var(--lime);
    stroke-width: 1.5;
  }
  .ldr text,
  .tick {
    fill: var(--lime);
    font: 700 10px "Outfit Variable", sans-serif;
    text-anchor: middle;
  }
  .ldr.hot rect {
    fill: var(--lime);
  }
  .ldr.hot text {
    fill: var(--lime-ink);
  }
  .tick {
    fill: var(--accent-mid);
    font-weight: 600;
  }
  .seek circle {
    fill: var(--lime);
  }
  .seek {
    animation: seek 7s var(--ease, ease-in-out) infinite;
  }
  @keyframes seek {
    0%,
    100% {
      transform: translate(0, 0);
    }
    40%,
    60% {
      transform: translate(26px, -19px);
    }
  }
  .track {
    fill: none;
    stroke: var(--lime);
    stroke-width: 3;
    stroke-linecap: round;
    stroke-dasharray: 62 100;
  }
  .arm {
    transform-origin: 110px 120px;
    transform: rotate(22deg);
    animation: sweep 7s ease-in-out infinite;
  }
  .arm line {
    stroke: var(--on-ink);
    stroke-width: 3;
  }
  .arm rect {
    fill: var(--on-ink);
  }
  .hub {
    fill: var(--lime);
  }
  @keyframes sweep {
    0%,
    100% {
      transform: rotate(-8deg);
    }
    40%,
    60% {
      transform: rotate(22deg);
    }
  }
  svg :global(.node) {
    fill: var(--lime);
  }

  /* Strip */
  .strip {
    overflow: hidden;
    padding: 16px 0;
    background: var(--lime);
  }
  .strip-track {
    display: flex;
    width: max-content;
    animation: marquee 38s linear infinite;
  }
  .strip ul {
    display: flex;
    gap: 10px;
    margin: 0;
    padding: 0 10px 0 0;
    list-style: none;
  }
  .strip li {
    padding: 7px 16px;
    border: 1.5px solid var(--ink);
    border-radius: 999px;
    color: var(--ink);
    font-size: 0.85rem;
    font-weight: 650;
    white-space: nowrap;
  }
  .strip li.solid {
    background: var(--ink);
    color: var(--on-ink);
  }
  @keyframes marquee {
    to {
      transform: translateX(-50%);
    }
  }

  /* Features */
  .statement {
    max-width: 30ch;
    margin: 0;
    font-size: clamp(1.45rem, 3vw, 2.2rem);
    font-weight: 500;
    line-height: 1.25;
    letter-spacing: -0.015em;
  }
  mark {
    padding: 0 0.12em;
    background: var(--lime);
    color: var(--lime-ink);
  }
  .tiles {
    display: grid;
    grid-template-columns: repeat(4, 1fr);
    gap: 14px;
    margin: clamp(40px, 6vw, 64px) 0 0;
    padding: 0;
    list-style: none;
  }
  .tiles li {
    padding: 22px 20px 24px;
    border: 1px solid var(--paper-line);
    border-radius: 16px;
    background: var(--paper-2);
  }
  .tiles h3 {
    font-size: 1.5rem;
    letter-spacing: -0.02em;
  }
  .tiles p {
    margin: 6px 0 0;
    color: var(--stone);
    font-size: 0.9rem;
  }
  @media (max-width: 860px) {
    .tiles {
      grid-template-columns: 1fr 1fr;
    }
  }

  /* Steps */
  .steps {
    margin: 0;
    padding: 0;
    list-style: none;
    border-top: 1px solid var(--ink-line);
  }
  .steps li {
    display: grid;
    grid-template-columns: 56px minmax(140px, 1fr) 2fr;
    align-items: baseline;
    gap: 20px;
    padding: 22px 0;
    border-bottom: 1px solid var(--ink-line);
  }
  .num {
    color: var(--lime);
    font-size: 0.85rem;
    font-weight: 700;
    font-variant-numeric: tabular-nums;
  }
  .steps h3 {
    font-size: clamp(1.2rem, 2vw, 1.5rem);
    letter-spacing: -0.02em;
  }
  .steps p {
    margin: 0;
    max-width: 58ch;
    color: var(--fog);
  }
  @media (max-width: 720px) {
    .steps li {
      grid-template-columns: 40px 1fr;
    }
    .steps p {
      grid-column: 2;
    }
  }

  /* Ways */
  .ways {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 16px;
  }
  .way {
    display: flex;
    flex-direction: column;
    padding: 14px 14px 22px;
    border: 1px solid var(--ink-line);
    border-radius: 22px;
    background: var(--ink);
    color: var(--on-ink);
  }
  .art {
    margin-bottom: 18px;
    border: 1px solid var(--panel-line);
    border-radius: 14px;
    background: linear-gradient(180deg, var(--panel-top), var(--panel-bottom));
  }
  .art svg {
    display: block;
    width: 100%;
    height: auto;
  }
  .where,
  .way h3,
  .way > p,
  .way a {
    margin-left: 8px;
    margin-right: 8px;
  }
  .where {
    margin-top: 0;
    margin-bottom: 6px;
    color: var(--accent-soft);
    font-size: 0.78rem;
    font-weight: 600;
  }
  .way h3 {
    font-size: 1.35rem;
    letter-spacing: -0.02em;
  }
  .way > p:not(.where) {
    margin-top: 8px;
    margin-bottom: 16px;
    color: var(--fog);
    font-size: 0.92rem;
  }
  .way a {
    margin-top: auto;
    color: var(--lime);
    font-size: 0.88rem;
    font-weight: 650;
    text-decoration: none;
  }
  .way a:hover {
    text-decoration: underline;
  }
  @media (max-width: 860px) {
    .ways {
      grid-template-columns: 1fr;
      max-width: 520px;
    }
  }

  /* Hardware */
  .stack {
    display: grid;
    gap: 26px;
  }
  .group h3 {
    margin-bottom: 12px;
    color: var(--fog);
    font-size: 0.78rem;
    font-weight: 600;
    letter-spacing: 0.08em;
  }
  .group ul {
    display: flex;
    flex-wrap: wrap;
    gap: 8px;
    margin: 0;
    padding: 0;
    list-style: none;
  }
  .group li {
    padding: 7px 15px;
    border: 1px solid var(--accent-dim);
    border-radius: 999px;
    font-size: 0.9rem;
  }

  /* Connect */
  .connect {
    display: grid;
    grid-template-columns: minmax(0, 1fr) minmax(0, 1.1fr);
    gap: clamp(32px, 6vw, 80px);
    align-items: start;
  }
  .big {
    margin-bottom: 14px;
    font-size: clamp(2.8rem, 6.4vw, 4.8rem);
  }
  .sub {
    max-width: 36ch;
    margin: 0;
    color: var(--stone);
  }
  .form {
    display: grid;
    grid-template-columns: minmax(0, 1fr);
    gap: 26px;
    padding: clamp(20px, 3vw, 30px);
    border: 1px solid var(--paper-line);
    border-radius: 22px;
    background: var(--paper-2);
  }
  .field {
    display: grid;
    grid-template-columns: minmax(0, 1fr);
    gap: 9px;
    margin: 0;
  }
  .field + .field {
    padding-top: 24px;
    border-top: 1px solid var(--paper-line);
  }
  .label {
    font-size: 0.85rem;
    font-weight: 650;
  }
  .wide {
    width: 100%;
  }
  .row {
    display: flex;
    gap: 8px;
  }
  input {
    flex: 1;
    width: 0;
    min-width: 0;
    min-height: 44px;
    padding: 0 16px;
    border: 1px solid var(--paper-line);
    border-radius: 12px;
    background: var(--paper);
    color: var(--paper-ink);
    font: inherit;
  }
  input:focus {
    outline: 2px solid var(--paper-ink);
    outline-offset: 1px;
  }
  input[aria-invalid="true"] {
    border-color: var(--lime-hi);
  }
  .dark-btn {
    background: var(--ink);
    color: var(--lime);
  }
  .dark-btn:hover:not(:disabled) {
    background: var(--ink-line);
  }
  small {
    color: var(--stone);
    font-size: 0.82rem;
  }
  .unsupported {
    margin: 0;
    padding: 12px 14px;
    border-radius: 12px;
    background: var(--paper);
    color: var(--stone);
    font-size: 0.9rem;
  }
  .error {
    margin: 0;
    padding: 10px 14px;
    border-radius: 12px;
    border: 1px solid var(--lime-hi);
    background: var(--paper);
    color: var(--paper-ink);
    font-size: 0.9rem;
  }
  @media (max-width: 860px) {
    .connect {
      grid-template-columns: minmax(0, 1fr);
    }
  }

  /* Footer */
  .foot {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    padding-top: 26px;
    padding-bottom: 26px;
    color: var(--fog);
    font-size: 0.85rem;
  }
  .foot a {
    color: var(--on-ink);
    text-decoration: none;
  }
  .foot a:hover {
    color: var(--lime);
  }

  /* Page load: the hero arrives in one short sequence. */
  .hero .kicker,
  h1,
  .lede,
  .cta,
  .panel {
    animation: rise 0.9s cubic-bezier(0.2, 0.7, 0.2, 1) both;
  }
  h1 {
    animation-delay: 0.08s;
  }
  .lede {
    animation-delay: 0.2s;
  }
  .cta {
    animation-delay: 0.3s;
  }
  .panel:nth-child(1) {
    animation-delay: 0.42s;
  }
  .panel:nth-child(2) {
    animation-delay: 0.52s;
  }
  .panel:nth-child(3) {
    animation-delay: 0.62s;
  }
  .orb {
    animation: fade-in 1.6s ease-out both;
  }
  @keyframes rise {
    from {
      opacity: 0;
      transform: translateY(26px);
    }
  }
  @keyframes fade-in {
    from {
      opacity: 0;
    }
  }
  .draw {
    stroke-dasharray: 100;
    animation: draw 2.4s 0.8s cubic-bezier(0.6, 0, 0.2, 1) both;
  }
  @keyframes draw {
    from {
      stroke-dashoffset: 100;
    }
    to {
      stroke-dashoffset: 0;
    }
  }

  /* Scroll reveal. .rv is only added by JS, so content is never hidden without it. */
  /* An animation (not a transition) so it never fights the cards' hover transition, and
     "backwards" fill so it lets go of the element once it has played. */
  .site :global(.rv:not(.in)) {
    opacity: 0;
  }
  .site :global(.rv.in) {
    animation: rise 0.8s cubic-bezier(0.2, 0.7, 0.2, 1) backwards;
    animation-delay: calc(var(--i, 0) * 90ms);
  }

  /* Hover: cards lift a little; buttons press. */
  .tiles li,
  .way {
    transition:
      transform 0.3s cubic-bezier(0.2, 0.7, 0.2, 1),
      border-color 0.3s ease;
  }
  .tiles li:hover,
  .way:hover {
    transform: translateY(-4px);
    border-color: var(--lime);
  }
  .btn {
    transition:
      transform 0.15s ease,
      background 0.2s ease,
      border-color 0.2s ease;
  }
  .btn:active:not(:disabled) {
    transform: scale(0.97);
  }

  @media (prefers-reduced-motion: reduce) {
    .seek,
    .arm,
    .strip-track,
    .sun,
    .moon,
    .orb,
    .hero .kicker,
    h1,
    .lede,
    .cta,
    .panel,
    .draw {
      animation: none;
    }
    .orb-sun,
    .orb-moon {
      transform: none;
    }
    .tiles li,
    .way,
    .btn {
      transition: none;
    }
    .tiles li:hover,
    .way:hover {
      transform: none;
    }
  }
</style>
