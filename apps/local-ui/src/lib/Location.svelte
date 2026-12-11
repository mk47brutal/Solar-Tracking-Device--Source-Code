<script lang="ts">
// Admin sets the tracker's coordinates (no GPS on the board). Saved on the tracker.
import { session } from "./session.svelte";

type Props = { lat: number | undefined; lon: number | undefined };
let { lat, lon }: Props = $props();

let editing = $state(false);
let latIn = $state("");
let lonIn = $state("");
let msg = $state<string | undefined>();

const parse = (s: string, max: number) => {
  const n = Number(s.trim());
  return s.trim() !== "" && Number.isFinite(n) && Math.abs(n) <= max ? n : undefined;
};
let latV = $derived(parse(latIn, 90));
let lonV = $derived(parse(lonIn, 180));

function edit() {
  latIn = lat?.toFixed(5) ?? "";
  lonIn = lon?.toFixed(5) ?? "";
  msg = undefined;
  editing = true;
}

function save(e: SubmitEvent) {
  e.preventDefault();
  if (latV === undefined || lonV === undefined) return;
  session.setLocation(latV, lonV);
  editing = false;
  msg = "Saved on the tracker.";
}

// Only secure pages (the apps, HTTPS) may ask for the device position.
const canLocate =
  typeof navigator !== "undefined" && "geolocation" in navigator && window.isSecureContext;
function locate() {
  msg = "Finding your position…";
  navigator.geolocation.getCurrentPosition(
    (p) => {
      latIn = p.coords.latitude.toFixed(5);
      lonIn = p.coords.longitude.toFixed(5);
      msg = "Position filled in. Press Save.";
    },
    () => (msg = "Could not get your position. Type it in instead."),
    { enableHighAccuracy: true, timeout: 15000 },
  );
}
</script>

<section aria-label="Location">
  {#if editing}
    <form onsubmit={save}>
      <label>Latitude <input bind:value={latIn} inputmode="decimal" aria-invalid={latV === undefined} placeholder="33.68440" /></label>
      <label>Longitude <input bind:value={lonIn} inputmode="decimal" aria-invalid={lonV === undefined} placeholder="73.04790" /></label>
      <div class="row">
        {#if canLocate}<button type="button" class="secondary" onclick={locate}>Use my position</button>{/if}
        <button type="button" class="secondary" onclick={() => (editing = false)}>Cancel</button>
        <button type="submit" disabled={latV === undefined || lonV === undefined}>Save</button>
      </div>
    </form>
  {:else}
    <button class="secondary" onclick={edit}>{lat === undefined ? "Set location" : "Change location"}</button>
  {/if}
  {#if msg}<p class="note" role="status">{msg}</p>{/if}
</section>

<style>
  section {
    width: 100%;
  }
  form {
    display: flex;
    flex-direction: column;
    gap: 8px;
  }
  label {
    display: flex;
    flex-direction: column;
    gap: 4px;
    font-size: 0.8rem;
    color: var(--muted);
  }
  .row {
    display: flex;
    flex-wrap: wrap;
    gap: 8px;
    justify-content: flex-end;
  }
  section > button {
    width: 100%;
  }
  .note {
    color: var(--muted);
    font-size: 0.8rem;
    margin: 6px 0 0;
  }
</style>
