<script lang="ts">
// Tracking mode: the most important state on the page, so it gets its own card.
import { light } from "./format";
import { session } from "./session.svelte";

type Props = { stale: boolean; admin: boolean };
let { stale, admin }: Props = $props();

let mode = $derived(session.telemetry?.mode);
let dark = $derived(light(session.telemetry?.ldr)?.dark ?? false);
let lost = $derived(session.phase === "lost");

let title = $derived(
  lost
    ? "Disconnected"
    : mode === "manual"
      ? "Manual control"
      : mode === "auto"
        ? dark
          ? "Auto · holding"
          : "Auto tracking"
        : "Mode unknown",
);
let detail = $derived(
  lost
    ? "The tracker stopped moving when the link dropped."
    : mode === "manual"
      ? "The panel moves only with the joystick."
      : mode === "auto"
        ? dark
          ? "Too dark to track. The panel holds its position."
          : "Following the brightest light from the four sensors."
        : "Waiting for the tracker to report its mode.",
);
let level = $derived(
  lost
    ? "bad"
    : stale
      ? "warn"
      : mode === "manual"
        ? "info"
        : mode === "auto" && !dark
          ? "ok"
          : "warn",
);
</script>

<div class="card mode">
  <div class="text">
    <span class="label">Tracking mode</span>
    <span class="title"><span class="dot {level}" class:pulse={level === "ok"}></span>{title}</span>
    <span class="meta">{detail}</span>
  </div>
  {#if admin}
    <div class="segmented" role="radiogroup" aria-label="Tracking mode">
      <button
        role="radio"
        aria-checked={mode === "auto"}
        disabled={lost}
        onclick={() => session.setMode("auto")}>Auto</button
      >
      <button
        role="radio"
        aria-checked={mode === "manual"}
        disabled={lost}
        onclick={() => session.setMode("manual")}>Manual</button
      >
    </div>
  {/if}
</div>

<style>
  .mode {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 16px;
    flex-wrap: wrap;
  }
  .text {
    display: flex;
    flex-direction: column;
    gap: 4px;
    min-width: 0;
  }
  .title {
    display: flex;
    align-items: center;
    gap: 10px;
    font-size: 1.2rem;
    font-weight: 600;
    letter-spacing: -0.01em;
  }
  .pulse {
    animation: pulse 2.4s var(--ease) infinite;
  }
  @keyframes pulse {
    50% {
      box-shadow: 0 0 0 6px var(--ok-soft);
    }
  }
  @media (prefers-reduced-motion: reduce) {
    .pulse {
      animation: none;
    }
  }
</style>
