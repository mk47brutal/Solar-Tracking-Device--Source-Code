<script lang="ts">
// One reading: quiet label, large number, small unit. `tint` only shows on phones, where the
// tiles take soft instrument colours; on desktop every tile is plain white.
type Props = {
  label: string;
  value: string;
  unit?: string;
  sub?: string | undefined;
  tint?: "green" | "teal" | "blue" | "peach";
  stale?: boolean;
  hero?: boolean;
};
let { label, value, unit = "", sub, tint, stale = false, hero = false }: Props = $props();
</script>

<div class="metric card {tint ?? ''}" class:hero>
  <span class="label">{label}</span>
  <span class="value" class:stale-val={stale}
    ><span class="num">{value}</span>{#if unit}<span class="unit">{unit}</span>{/if}</span
  >
  {#if sub}<span class="meta">{sub}</span>{/if}
</div>

<style>
  .metric {
    display: flex;
    flex-direction: column;
    gap: 6px;
    padding: 16px 18px;
  }
  .value {
    font-size: 1.75rem;
    font-weight: 600;
    line-height: 1.1;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .unit {
    font-size: 0.55em;
  }
  @media (max-width: 639px) {
    .metric {
      border-color: transparent;
      box-shadow: none;
    }
    .green {
      background: var(--accent-soft);
    }
    .teal {
      background: var(--teal-soft);
    }
    .blue {
      background: var(--blue-soft);
    }
    .peach {
      background: var(--peach-soft);
    }
    .value {
      font-size: 1.6rem;
    }
    .hero .value {
      font-size: 3rem;
    }
  }
</style>
