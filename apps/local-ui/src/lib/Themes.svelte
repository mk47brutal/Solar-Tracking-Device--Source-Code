<script lang="ts">
// Theme picker. Each card is a live miniature: the preview box carries its own data-theme,
// so it shows the real colours, radius and shadow of that theme.
import { type Choice, THEMES, type ThemeId, theme } from "./theme.svelte";

const GROUPS = ["Basic", "Light", "Dark"] as const;
</script>

{#snippet preview(id: ThemeId)}
  <span class="pv" data-theme={id} aria-hidden="true">
    <span class="pv-side"><i></i><i class="on"></i><i></i></span>
    <span class="pv-main">
      <span class="pv-card">
        <b></b>
        <svg viewBox="0 0 60 18" preserveAspectRatio="none"
          ><path d="M0 15 L10 12 L20 13 L30 7 L40 9 L50 4 L60 5" /></svg
        >
      </span>
      <span class="pv-row"><span class="pv-chip"></span><span class="pv-btn"></span></span>
    </span>
  </span>
{/snippet}

{#snippet option(id: Choice, name: string, note: string)}
  <button
    class="opt"
    role="radio"
    aria-checked={theme.choice === id}
    onclick={() => theme.set(id)}
  >
    {#if id === "system"}
      <span class="split">{@render preview("light")}{@render preview("dark")}</span>
    {:else}
      {@render preview(id)}
    {/if}
    <span class="txt">
      <span class="name">{name}</span>
      <span class="meta">{note}</span>
    </span>
    <span class="check" aria-hidden="true"></span>
  </button>
{/snippet}

<div class="themes" role="radiogroup" aria-label="Theme">
  {#each GROUPS as g (g)}
    <section>
      <h2 class="label">{g === "Basic" ? "Light and dark" : `${g} themes`}</h2>
      <div class="grid">
        {#if g === "Basic"}
          {@render option("system", "Match system", "Light or dark, following this device")}
        {/if}
        {#each THEMES.filter((t) => t.group === g) as t (t.id)}
          {@render option(t.id, t.name, t.note)}
        {/each}
      </div>
    </section>
  {/each}
  <p class="meta foot">Your choice is saved on this device only. Other people keep their own.</p>
</div>

<style>
  .themes {
    display: flex;
    flex-direction: column;
    gap: 22px;
  }
  h2 {
    display: block;
    margin: 0 0 10px 2px;
    font-weight: 500;
    text-transform: uppercase;
    letter-spacing: 0.06em;
    font-size: 0.7rem;
  }
  .grid {
    display: grid;
    grid-template-columns: repeat(auto-fill, minmax(210px, 1fr));
    gap: 12px;
  }
  .opt {
    position: relative;
    display: flex;
    flex-direction: column;
    align-items: stretch;
    gap: 10px;
    min-height: 0;
    padding: 10px 10px 12px;
    text-align: left;
    background: var(--surface);
    color: var(--text);
    border: 1px solid var(--line);
    border-radius: var(--radius);
    box-shadow: var(--shadow);
    font-weight: 400;
  }
  .opt:hover:not(:disabled) {
    background: var(--surface);
    border-color: var(--line-strong);
  }
  .opt[aria-checked="true"] {
    border-color: var(--accent);
    box-shadow: 0 0 0 1px var(--accent), var(--shadow);
  }
  .txt {
    display: flex;
    flex-direction: column;
    gap: 2px;
    padding: 0 4px;
  }
  .name {
    font-weight: 600;
    font-size: 0.92rem;
  }
  .check {
    position: absolute;
    top: 16px;
    right: 16px;
    width: 18px;
    height: 18px;
    border-radius: 50%;
    background: var(--accent);
    box-shadow: 0 0 0 3px var(--surface);
    opacity: 0;
    transform: scale(0.6);
    transition:
      opacity 150ms,
      transform 150ms var(--ease);
  }
  .check::after {
    content: "";
    position: absolute;
    left: 6px;
    top: 3px;
    width: 4px;
    height: 8px;
    border: solid var(--on-accent);
    border-width: 0 2px 2px 0;
    transform: rotate(45deg);
  }
  .opt[aria-checked="true"] .check {
    opacity: 1;
    transform: none;
  }

  /* Miniature dashboard */
  .split {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 4px;
  }
  .split .pv-side {
    display: none;
  }
  .pv {
    display: flex;
    gap: 6px;
    height: 92px;
    padding: 8px;
    box-sizing: border-box;
    border-radius: calc(var(--radius-sm) * 0.8);
    background-color: var(--bg);
    background-image: var(--bg-image);
    overflow: hidden;
  }
  .pv-side {
    display: flex;
    flex-direction: column;
    gap: 5px;
    width: 22%;
    padding: 6px 4px;
    border-radius: 6px;
    background: var(--surface);
  }
  .pv-side i {
    height: 5px;
    border-radius: 3px;
    background: var(--line-strong);
  }
  .pv-side i.on {
    background: var(--accent);
  }
  .pv-main {
    flex: 1;
    display: flex;
    flex-direction: column;
    gap: 6px;
    min-width: 0;
  }
  .pv-card {
    flex: 1;
    display: flex;
    flex-direction: column;
    gap: 4px;
    padding: 6px;
    border-radius: calc(var(--radius) * 0.45);
    background: var(--surface);
    border: 1px solid var(--line);
    backdrop-filter: var(--glass);
  }
  .pv-card b {
    width: 40%;
    height: 5px;
    border-radius: 3px;
    background: var(--text);
    opacity: 0.8;
  }
  .pv-card svg {
    flex: 1;
    width: 100%;
  }
  .pv-card path {
    fill: none;
    stroke: var(--accent);
    stroke-width: 1.6;
    vector-effect: non-scaling-stroke;
  }
  .pv-row {
    display: flex;
    gap: 6px;
    height: 14px;
  }
  .pv-chip {
    flex: 1;
    border-radius: calc(var(--btn-radius) * 0.5);
    background: var(--surface-2);
    border: 1px solid var(--line);
  }
  .pv-btn {
    width: 34%;
    border-radius: calc(var(--btn-radius) * 0.5);
    background: var(--accent);
  }
  .foot {
    margin: -6px 0 0 2px;
  }
</style>
