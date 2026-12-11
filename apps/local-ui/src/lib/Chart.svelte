<script lang="ts">
// Thin line chart for recent telemetry. The first series gets a faint area fill.
// Lines are drawn in a stretched SVG; labels are HTML so text never distorts.
type Series = { label: string; color: string; values: readonly (number | undefined)[] };
type Props = {
  series: Series[];
  times: readonly number[];
  unit: string;
  digits?: number;
  height?: number;
  /** Lowest value the axis should show, e.g. 0 for power. */
  floor?: number;
};
let { series, times, unit, digits = 1, height = 180, floor }: Props = $props();

const W = 600;

let scale = $derived.by(() => {
  let lo = Number.POSITIVE_INFINITY;
  let hi = Number.NEGATIVE_INFINITY;
  for (const s of series)
    for (const v of s.values)
      if (v !== undefined) {
        lo = Math.min(lo, v);
        hi = Math.max(hi, v);
      }
  if (!Number.isFinite(lo)) return undefined;
  if (floor !== undefined) lo = Math.min(lo, floor);
  if (hi - lo < 1e-6) {
    hi += 1;
    lo -= floor !== undefined && lo - 1 < floor ? 0 : 1;
  }
  const pad = (hi - lo) * 0.08;
  return { lo: floor !== undefined && lo >= floor ? lo : lo - pad, hi: hi + pad };
});

let t0 = $derived(times[0] ?? 0);
let span = $derived(Math.max(1, (times.at(-1) ?? 0) - t0));

function path(values: readonly (number | undefined)[], area: boolean): string {
  const sc = scale;
  if (!sc) return "";
  let d = "";
  let open = false;
  let first = 0;
  let last = 0;
  values.forEach((v, k) => {
    if (v === undefined) {
      open = false;
      return;
    }
    const x = (((times[k] ?? t0) - t0) / span) * W;
    const y = height - ((v - sc.lo) / (sc.hi - sc.lo)) * height;
    if (!open) first = x;
    d += `${open ? "L" : "M"}${x.toFixed(1)} ${y.toFixed(1)}`;
    last = x;
    open = true;
  });
  return area && d ? `${d}L${last.toFixed(1)} ${height}L${first.toFixed(1)} ${height}Z` : d;
}

let ticks = $derived(
  scale ? [scale.hi, (scale.hi + scale.lo) / 2, scale.lo].map((v) => v.toFixed(digits)) : [],
);
let minutes = $derived(Math.round(span / 60000));
</script>

<div class="chart" style:--h="{height}px">
  {#if scale && times.length > 1}
    <div class="axis" aria-hidden="true">
      {#each ticks as t, k (k)}<span>{t}</span>{/each}
    </div>
    <svg viewBox="0 0 {W} {height}" preserveAspectRatio="none" role="img" aria-label="{series
        .map((s) => s.label)
        .join(', ')} over the last {minutes || 1} min">
      {#each [0, 0.5, 1] as g (g)}
        <line x1="0" x2={W} y1={g * height} y2={g * height} class="grid" />
      {/each}
      {#if series[0]}
        <path d={path(series[0].values, true)} fill={series[0].color} opacity="0.08" />
      {/if}
      {#each series as s (s.label)}
        <path d={path(s.values, false)} fill="none" stroke={s.color} class="line" />
      {/each}
    </svg>
    <div class="x" aria-hidden="true">
      <span>{minutes >= 1 ? `${minutes} min ago` : "Just now"}</span><span>Now</span>
    </div>
  {:else}
    <p class="empty">Waiting for data…</p>
  {/if}
  {#if series.length > 1}
    <ul class="legend">
      {#each series as s (s.label)}
        <li><span style:background={s.color}></span>{s.label}</li>
      {/each}
      <li class="u">{unit}</li>
    </ul>
  {/if}
</div>

<style>
  .chart {
    position: relative;
    display: grid;
    grid-template-columns: auto 1fr;
    column-gap: 10px;
  }
  .axis {
    grid-row: 1;
    height: var(--h);
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    font-size: 0.7rem;
    color: var(--faint);
    font-variant-numeric: tabular-nums;
    text-align: right;
    line-height: 1;
    margin: -0.35em 0;
  }
  svg {
    grid-row: 1;
    width: 100%;
    height: var(--h);
    overflow: visible;
  }
  .grid {
    stroke: var(--line);
    stroke-width: 1;
    vector-effect: non-scaling-stroke;
    stroke-dasharray: 3 4;
  }
  .line {
    stroke-width: 1.8;
    vector-effect: non-scaling-stroke;
    stroke-linejoin: round;
    stroke-linecap: round;
  }
  .x {
    grid-column: 2;
    display: flex;
    justify-content: space-between;
    font-size: 0.7rem;
    color: var(--faint);
    margin-top: 6px;
  }
  .empty {
    grid-column: 1 / -1;
    height: var(--h);
    display: grid;
    place-items: center;
    margin: 0;
    color: var(--faint);
    font-size: 0.85rem;
    background: var(--surface-2);
    border-radius: var(--radius-sm);
  }
  .legend {
    grid-column: 1 / -1;
    display: flex;
    flex-wrap: wrap;
    gap: 14px;
    list-style: none;
    padding: 0;
    margin: 10px 0 0;
    font-size: 0.75rem;
    color: var(--muted);
  }
  .legend li {
    display: flex;
    align-items: center;
    gap: 6px;
  }
  .legend span {
    width: 10px;
    height: 2px;
    border-radius: 1px;
  }
  .legend .u {
    margin-left: auto;
    color: var(--faint);
  }
</style>
