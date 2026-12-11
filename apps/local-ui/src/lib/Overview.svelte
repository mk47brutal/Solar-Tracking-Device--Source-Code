<script lang="ts">
// Admin home: mode, the six readings that matter, recent power and hardware health.
import Chart from "./Chart.svelte";
import { fmt, light, powerStats } from "./format";
import Metric from "./Metric.svelte";
import ModeCard from "./ModeCard.svelte";
import Status from "./Status.svelte";
import { session } from "./session.svelte";

type Props = { stale: boolean };
let { stale }: Props = $props();

let t = $derived(session.telemetry);
let l = $derived(light(t?.ldr));
let stats = $derived(powerStats(session.history));

type Key = "p" | "v" | "i";
const CHARTS: Record<Key, { label: string; unit: string; digits: number }> = {
  p: { label: "Power", unit: "W", digits: 1 },
  v: { label: "Voltage", unit: "V", digits: 1 },
  i: { label: "Current", unit: "A", digits: 2 },
};
let chart = $state<Key>("p");
let times = $derived(session.history.map((s) => s.t));
let values = $derived(session.history.map((s) => s.tel[chart]));
</script>

<div class="page">
  <ModeCard {stale} admin />

  <div class="metrics">
    <div class="hero-slot">
      <Metric label="Solar power" value={fmt(t?.p, 1)} unit="W" tint="green" {stale} hero
        sub={stats.peak === undefined ? undefined : `Peak ${fmt(stats.peak, 1)} W in the last 5 min`} />
    </div>
    <Metric label="Panel voltage" value={fmt(t?.v, 2)} unit="V" tint="blue" {stale} />
    <Metric label="Panel current" value={fmt(t?.i, 2)} unit="A" tint="teal" {stale} />
    <Metric label="Pan" value={fmt(t?.pan, 0)} unit="°" tint="peach" {stale} />
    <Metric label="Tilt" value={fmt(t?.tilt, 0)} unit="°" tint="peach" {stale} />
    <Metric
      label="Tracking error"
      value={l && !l.dark ? fmt(l.error * 100, 1) : "–"}
      unit={l && !l.dark ? "%" : ""}
      sub={!l ? "No light sensor data" : l.dark ? "Too dark to measure" : l.error < 0.06 ? "On target" : "Correcting"}
      tint="blue"
      {stale}
    />
  </div>

  <div class="row">
    <section class="card chart-card">
      <div class="card-head">
        <div>
          <h2 class="card-title">{CHARTS[chart].label}</h2>
          <span class="meta">Last 5 minutes · {CHARTS[chart].unit}</span>
        </div>
        <div class="segmented" role="group" aria-label="Chart">
          {#each Object.keys(CHARTS) as Key[] as k (k)}
            <button aria-pressed={chart === k} onclick={() => (chart = k)}>{CHARTS[k].label}</button>
          {/each}
        </div>
      </div>
      <Chart
        series={[{ label: CHARTS[chart].label, color: "var(--accent)", values }]}
        {times}
        unit={CHARTS[chart].unit}
        digits={CHARTS[chart].digits}
        floor={0}
      />
      <dl class="stats">
        <div><dt class="label">Peak power</dt><dd class="num">{fmt(stats.peak, 1)}<span class="unit">W</span></dd></div>
        <div><dt class="label">Average power</dt><dd class="num">{fmt(stats.avg, 1)}<span class="unit">W</span></dd></div>
        <div><dt class="label">Energy</dt><dd class="num">{fmt(stats.wh, 2)}<span class="unit">Wh</span></dd></div>
      </dl>
      <p class="meta">Totals cover the time this page has been open.</p>
    </section>

    <section class="card">
      <div class="card-head"><h2 class="card-title">Hardware</h2></div>
      <Status {stale} />
    </section>
  </div>
</div>

<style>
  .page {
    display: flex;
    flex-direction: column;
    gap: 16px;
  }
  .metrics {
    display: grid;
    grid-template-columns: repeat(6, minmax(0, 1fr));
    gap: 12px;
  }
  .hero-slot {
    display: contents;
  }
  .row {
    display: grid;
    grid-template-columns: minmax(0, 1.75fr) minmax(260px, 1fr);
    gap: 16px;
    align-items: start;
  }
  .stats {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 12px;
    margin: 18px 0 6px;
    padding-top: 14px;
    border-top: 1px solid var(--line);
  }
  dd {
    margin: 2px 0 0;
    font-size: 1.15rem;
    font-weight: 600;
  }
  .unit {
    font-size: 0.7em;
  }
  .stats + .meta {
    margin: 0;
  }
  @media (max-width: 1199px) {
    .metrics {
      grid-template-columns: repeat(3, minmax(0, 1fr));
    }
  }
  @media (max-width: 959px) {
    .row {
      grid-template-columns: 1fr;
    }
  }
  @media (max-width: 639px) {
    .metrics {
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 10px;
    }
    .hero-slot,
    .metrics > :global(:last-child) {
      display: block;
      grid-column: 1 / -1;
    }
    .card-head {
      flex-wrap: wrap;
    }
  }
</style>
