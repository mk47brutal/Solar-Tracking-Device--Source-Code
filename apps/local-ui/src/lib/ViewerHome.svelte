<script lang="ts">
// Viewer: the tracker only sends voltage and coordinates to viewers, so that is all we show.
import Chart from "./Chart.svelte";
import { coord, fmt } from "./format";
import { session } from "./session.svelte";

type Props = { stale: boolean };
let { stale }: Props = $props();

let t = $derived(session.telemetry);
let times = $derived(session.history.map((s) => s.t));
let volts = $derived(session.history.map((s) => s.tel.v));
</script>

<div class="viewer">
  <section class="card hero">
    <span class="label">Panel voltage</span>
    <span class="big" class:stale-val={stale}
      ><span class="num">{fmt(t?.v, 2)}</span><span class="unit">V</span></span
    >
    <Chart series={[{ label: "Voltage", color: "var(--accent)", values: volts }]} {times} unit="V" height={110} floor={0} />
  </section>

  <section class="card">
    <span class="label">Location</span>
    {#if t?.lat === undefined}
      <p class="none">The owner hasn't set the location yet.</p>
    {:else}
      <p class="coords num" class:stale-val={stale}>
        {coord(t.lat, "N", "S")}<br />{coord(t.lon, "E", "W")}
      </p>
    {/if}
  </section>
</div>

<style>
  .viewer {
    display: flex;
    flex-direction: column;
    gap: 14px;
    max-width: 560px;
    margin: 0 auto;
    width: 100%;
  }
  .hero {
    display: flex;
    flex-direction: column;
    gap: 6px;
    padding: 22px 22px 18px;
  }
  .big {
    font-size: 3.4rem;
    font-weight: 600;
    line-height: 1.05;
    margin-bottom: 14px;
  }
  .big .unit {
    font-size: 0.42em;
  }
  .coords {
    margin: 6px 0 0;
    font-size: 1.3rem;
    font-weight: 600;
    line-height: 1.35;
  }
  .none {
    margin: 6px 0 0;
    color: var(--muted);
  }
  @media (max-width: 639px) {
    .hero {
      background: var(--accent-soft);
      border-color: transparent;
      box-shadow: none;
    }
  }
</style>
