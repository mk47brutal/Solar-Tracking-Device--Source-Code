<script lang="ts">
// Admin telemetry: small trend charts plus every value the tracker reports, as a table.
import Chart from "./Chart.svelte";
import { clock, coord, fmt, light, signal } from "./format";
import { session } from "./session.svelte";

type Props = { stale: boolean };
let { stale }: Props = $props();

let t = $derived(session.telemetry);
let h = $derived(session.history);
let times = $derived(h.map((s) => s.t));
const pick = (f: (s: (typeof h)[number]) => number | undefined) => h.map(f);
let ldrAvg = $derived(
  pick((s) => (s.tel.ldr ? s.tel.ldr.reduce((a, b) => a + b, 0) / 4 : undefined)),
);
let l = $derived(light(t?.ldr));

type Row = { label: string; value: string; unit?: string };
let rows = $derived.by((): Row[] => {
  const sig = signal(t?.rssi);
  return [
    { label: "Panel voltage", value: fmt(t?.v, 2), unit: "V" },
    { label: "Panel current", value: fmt(t?.i, 3), unit: "A" },
    { label: "Power", value: fmt(t?.p, 2), unit: "W" },
    { label: "Pan", value: fmt(t?.pan, 1), unit: "°" },
    { label: "Tilt", value: fmt(t?.tilt, 1), unit: "°" },
    {
      label: "Tracking error",
      value: l && !l.dark ? fmt(l.error * 100, 1) : "–",
      unit: l && !l.dark ? "%" : "",
    },
    { label: "Light sensors", value: t?.ldr ? t.ldr.join(" · ") : "–" },
    {
      label: "Gyro pitch / roll",
      value: t?.pitch === undefined ? "Not detected" : `${fmt(t.pitch, 1)}° / ${fmt(t.roll, 1)}°`,
    },
    {
      label: "Chip temperature",
      value: t?.chip === undefined ? "Not reported" : fmt(t.chip, 1),
      unit: t?.chip === undefined ? "" : "°C",
    },
    {
      label: "Air temperature",
      value: t?.air === undefined ? "No sensor" : fmt(t.air, 1),
      unit: t?.air === undefined ? "" : "°C",
    },
    { label: "Wi-Fi signal", value: t?.rssi ? `${t.rssi} dBm · ${sig.text}` : sig.text },
    { label: "IP address", value: t?.ip || "–" },
    { label: "Coordinates", value: `${coord(t?.lat, "N", "S")}, ${coord(t?.lon, "E", "W")}` },
    { label: "Mode", value: t?.mode === "auto" ? "Auto" : t?.mode === "manual" ? "Manual" : "–" },
    { label: "Last frame", value: session.lastTelemetryAt ? clock(session.lastTelemetryAt) : "–" },
  ];
});
</script>

<div class="grid">
  <section class="card wide">
    <div class="card-head">
      <div><h2 class="card-title">Power</h2><span class="meta">Last 5 minutes · W</span></div>
    </div>
    <Chart series={[{ label: "Power", color: "var(--accent)", values: pick((s) => s.tel.p) }]} {times} unit="W" floor={0} height={200} />
  </section>

  <section class="card">
    <div class="card-head"><div><h2 class="card-title">Voltage</h2><span class="meta">V</span></div></div>
    <Chart series={[{ label: "Voltage", color: "var(--accent)", values: pick((s) => s.tel.v) }]} {times} unit="V" digits={1} height={140} floor={0} />
  </section>

  <section class="card">
    <div class="card-head"><div><h2 class="card-title">Current</h2><span class="meta">A</span></div></div>
    <Chart series={[{ label: "Current", color: "var(--accent)", values: pick((s) => s.tel.i) }]} {times} unit="A" digits={2} height={140} floor={0} />
  </section>

  <section class="card">
    <div class="card-head"><div><h2 class="card-title">Panel position</h2><span class="meta">Degrees</span></div></div>
    <Chart
      series={[
        { label: "Pan", color: "var(--accent)", values: pick((s) => s.tel.pan) },
        { label: "Tilt", color: "var(--teal)", values: pick((s) => s.tel.tilt) },
      ]}
      {times}
      unit="°"
      digits={0}
      height={140}
    />
  </section>

  <section class="card">
    <div class="card-head"><div><h2 class="card-title">Light level</h2><span class="meta">Average of 4 sensors · 0 – 4095</span></div></div>
    <Chart series={[{ label: "Light", color: "var(--amber)", values: ldrAvg }]} {times} unit="" digits={0} height={140} floor={0} />
  </section>

  <section class="card wide">
    <div class="card-head">
      <h2 class="card-title">All readings</h2>
      <span class="meta">{stale ? "Last known values" : "Live"}</span>
    </div>
    <dl class:stale-val={stale}>
      {#each rows as r (r.label)}
        <div>
          <dt>{r.label}</dt>
          <dd><span class="num">{r.value}</span>{#if r.unit}<span class="unit">{r.unit}</span>{/if}</dd>
        </div>
      {/each}
    </dl>
  </section>
</div>

<style>
  .grid {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 16px;
  }
  .wide {
    grid-column: 1 / -1;
  }
  dl {
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    column-gap: 32px;
    margin: 0;
  }
  dl > div {
    display: flex;
    justify-content: space-between;
    gap: 12px;
    padding: 10px 0;
    border-bottom: 1px solid var(--line);
    font-size: 0.88rem;
    min-width: 0;
  }
  dt {
    color: var(--muted);
  }
  dd {
    margin: 0;
    font-weight: 500;
    text-align: right;
    overflow-wrap: anywhere;
  }
  @media (max-width: 1099px) {
    dl {
      grid-template-columns: repeat(2, minmax(0, 1fr));
    }
  }
  @media (max-width: 759px) {
    .grid,
    dl {
      grid-template-columns: 1fr;
    }
  }
</style>
