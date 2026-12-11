<script lang="ts">
// The four LDRs as a 2×2 grid (same layout as on the panel). Brighter cells take more green;
// the marker sits toward the brighter side, which is where auto mode will turn.
import { LDR_MAX } from "@solar/protocol";

type Props = { ldr: readonly [number, number, number, number] | undefined; stale?: boolean };
let { ldr, stale = false }: Props = $props();

const names = ["Top left", "Top right", "Bottom left", "Bottom right"];

let dot = $derived.by(() => {
  if (!ldr) return { x: 50, y: 50 };
  const [tl, tr, bl, br] = ldr;
  const sum = tl + tr + bl + br || 1;
  const dx = (tr + br - (tl + bl)) / sum;
  const dy = (bl + br - (tl + tr)) / sum;
  return { x: 50 + dx * 45, y: 50 + dy * 45 };
});
</script>

<div class="grid" class:stale-val={stale} role="group" aria-label="Light sensors">
  {#each names as name, k (name)}
    {@const v = ldr?.[k]}
    <div class="cell" style:--lvl={v === undefined ? 0 : v / LDR_MAX}>
      <span class="label">{name}</span>
      <span class="num v">{v ?? "–"}</span>
      <span class="bar"><span style:width="{v === undefined ? 0 : (v / LDR_MAX) * 100}%"></span></span>
    </div>
  {/each}
  <span class="marker" style:left="{dot.x}%" style:top="{dot.y}%" aria-hidden="true"></span>
</div>

<style>
  .grid {
    position: relative;
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 6px;
  }
  .cell {
    display: flex;
    flex-direction: column;
    gap: 4px;
    padding: 12px 14px;
    border-radius: var(--radius-sm);
    background: color-mix(in srgb, var(--accent-soft) calc(var(--lvl) * 100%), var(--surface-2));
    transition: background 400ms var(--ease);
  }
  .v {
    font-size: 1.15rem;
    font-weight: 600;
  }
  .bar {
    height: 3px;
    border-radius: 2px;
    background: var(--line);
    overflow: hidden;
  }
  .bar span {
    display: block;
    height: 100%;
    background: var(--accent);
    transition: width 400ms var(--ease);
  }
  .marker {
    position: absolute;
    width: 12px;
    height: 12px;
    margin: -6px 0 0 -6px;
    border-radius: 50%;
    background: var(--amber);
    box-shadow: 0 0 0 4px var(--amber-soft);
    transition:
      left 450ms var(--ease),
      top 450ms var(--ease);
  }
</style>
