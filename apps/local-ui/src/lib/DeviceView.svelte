<script lang="ts">
// Device: network, location and temperatures, plus the admin session.
import { clock, coord, fmt, signal } from "./format";
import Location from "./Location.svelte";
import { session } from "./session.svelte";

type Props = { stale: boolean };
let { stale }: Props = $props();

let t = $derived(session.telemetry);
let sig = $derived(signal(t?.rssi));
</script>

<div class="grid">
  <section class="card">
    <div class="card-head"><h2 class="card-title">Network</h2></div>
    <dl class:stale-val={stale}>
      <div><dt>Connected via</dt><dd>{session.via === "ble" ? "Bluetooth" : "Wi-Fi"}</dd></div>
      <div><dt>Router IP address</dt><dd class="num">{t?.ip || "–"}</dd></div>
      <div>
        <dt>Router signal</dt>
        <dd><span class="dot {sig.level}"></span> {t?.rssi ? `${t.rssi} dBm · ` : ""}{sig.text}</dd>
      </div>
      <div><dt>Own access point</dt><dd class="num">192.168.4.1</dd></div>
      <div><dt>Last frame</dt><dd class="num">{session.lastTelemetryAt ? clock(session.lastTelemetryAt) : "–"}</dd></div>
    </dl>
  </section>

  <section class="card">
    <div class="card-head"><h2 class="card-title">Location</h2></div>
    <p class="coords num" class:stale-val={stale}>
      {coord(t?.lat, "N", "S")}<br />{coord(t?.lon, "E", "W")}
    </p>
    <Location lat={t?.lat} lon={t?.lon} />
    <p class="meta">No GPS on the board. Viewers see these coordinates.</p>
  </section>

  <section class="card">
    <div class="card-head"><h2 class="card-title">Temperature</h2></div>
    <dl class:stale-val={stale}>
      <div><dt>ESP32 chip</dt><dd class="num">{t?.chip === undefined ? "Not reported" : `${fmt(t.chip, 1)} °C`}</dd></div>
      <div><dt>Air (MPU6050)</dt><dd class="num">{t?.air === undefined ? "No sensor" : `${fmt(t.air, 1)} °C`}</dd></div>
    </dl>
  </section>

  <section class="card">
    <div class="card-head"><h2 class="card-title">Session</h2></div>
    <p class="meta">Signed in as admin. Viewers only see voltage and coordinates.</p>
    <button class="secondary" onclick={() => session.logout()}>Log out</button>
  </section>
</div>

<style>
  .grid {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 16px;
    align-items: start;
  }
  dl {
    margin: 0;
  }
  dl > div {
    display: flex;
    justify-content: space-between;
    gap: 12px;
    padding: 10px 0;
    border-top: 1px solid var(--line);
    font-size: 0.88rem;
  }
  dl > div:first-child {
    border-top: none;
    padding-top: 0;
  }
  dt {
    color: var(--muted);
  }
  dd {
    margin: 0;
    font-weight: 500;
    display: flex;
    align-items: center;
    gap: 6px;
  }
  .coords {
    margin: 0 0 14px;
    font-size: 1.3rem;
    font-weight: 600;
    line-height: 1.35;
  }
  .meta {
    display: block;
    margin: 10px 0 0;
  }
  section > button {
    margin-top: 14px;
    width: 100%;
  }
  @media (max-width: 759px) {
    .grid {
      grid-template-columns: 1fr;
    }
  }
</style>
