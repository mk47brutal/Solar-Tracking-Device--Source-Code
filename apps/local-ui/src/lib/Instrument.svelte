<script lang="ts">
// Panel position plane: pan across, tilt up. The ring is where the panel points now; the
// short line shows which way the light sensors are pulling it (what auto mode will do next).
import type { Light } from "./format";

type Props = {
  pan: number | undefined;
  tilt: number | undefined;
  light: Light | undefined;
  stale?: boolean;
};
let { pan, tilt, light, stale = false }: Props = $props();

const S = 200;
const M = 14; // inner margin
const span = S - 2 * M;

let pos = $derived(
  pan === undefined || tilt === undefined
    ? undefined
    : { x: M + (pan / 180) * span, y: M + (1 - tilt / 180) * span },
);

let pull = $derived.by(() => {
  if (!pos || !light || light.dark || light.error < 0.06) return undefined;
  const k = Math.min(1, light.error / 0.25) * 34;
  const len = Math.hypot(light.x, light.y) || 1;
  return { x: pos.x + (light.x / len) * k, y: pos.y - (light.y / len) * k };
});
</script>

<div class="wrap" class:stale-val={stale}>
  <svg viewBox="0 0 {S} {S}" role="img" aria-label={pos
      ? `Panel at pan ${pan?.toFixed(0)} degrees, tilt ${tilt?.toFixed(0)} degrees`
      : "Panel position unknown"}>
    <rect x="0.5" y="0.5" width={S - 1} height={S - 1} rx="18" class="plate" />
    {#each [0, 0.25, 0.5, 0.75, 1] as g (g)}
      <line x1={M + g * span} x2={M + g * span} y1={M} y2={S - M} class:mid={g === 0.5} />
      <line y1={M + g * span} y2={M + g * span} x1={M} x2={S - M} class:mid={g === 0.5} />
    {/each}
    {#if pos}
      <line x1={pos.x} x2={pos.x} y1={M} y2={S - M} class="cross" />
      <line y1={pos.y} y2={pos.y} x1={M} x2={S - M} class="cross" />
      {#if pull}
        <line x1={pos.x} y1={pos.y} x2={pull.x} y2={pull.y} class="pull" />
        <circle cx={pull.x} cy={pull.y} r="3" class="sun" />
      {/if}
      <g class="reticle" style:transform="translate({pos.x}px, {pos.y}px)">
        <circle r="9" />
        <circle r="2.2" class="core" />
      </g>
    {/if}
  </svg>
  <div class="ax ax-x"><span>0°</span><span>Pan</span><span>180°</span></div>
  <div class="ax ax-y"><span>180°</span><span>Tilt</span><span>0°</span></div>
</div>

<style>
  .wrap {
    position: relative;
    display: grid;
    grid-template-columns: 28px 1fr;
    grid-template-rows: 1fr auto;
    gap: 6px;
  }
  svg {
    grid-column: 2;
    width: 100%;
    aspect-ratio: 1;
    max-height: 420px;
    overflow: visible;
  }
  .plate {
    fill: var(--surface-2);
    stroke: var(--line);
  }
  line {
    stroke: var(--line-strong);
    stroke-width: 0.6;
    opacity: 0.7;
  }
  line.mid {
    stroke-dasharray: 2 3;
    opacity: 1;
  }
  .cross {
    stroke: var(--accent);
    opacity: 0.35;
    stroke-width: 0.8;
  }
  .pull {
    stroke: var(--amber);
    stroke-width: 1.6;
    stroke-linecap: round;
    opacity: 1;
  }
  .sun {
    fill: var(--amber);
  }
  .reticle {
    transition: transform 450ms var(--ease);
  }
  .reticle circle {
    fill: var(--surface);
    stroke: var(--accent);
    stroke-width: 2;
  }
  .reticle .core {
    fill: var(--accent);
    stroke: none;
  }
  .ax {
    display: flex;
    justify-content: space-between;
    font-size: 0.68rem;
    color: var(--faint);
  }
  .ax-x {
    grid-column: 2;
    grid-row: 2;
  }
  .ax-y {
    grid-column: 1;
    grid-row: 1;
    flex-direction: column;
    align-items: flex-end;
    padding: 4px 0;
  }
  .ax-y span:nth-child(2),
  .ax-x span:nth-child(2) {
    color: var(--muted);
  }
</style>
