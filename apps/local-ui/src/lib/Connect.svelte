<script lang="ts">
// Start screen. On the tracker's own page (and the PC viewer server) it connects as a viewer
// straight away; the Android app first asks for the tracker's address.
import { onMount } from "svelte";
import Logo from "./Logo.svelte";
import {
  canOpenByAddress,
  isValidHost,
  needsHost,
  savedHost,
  TARGET,
  trackerPageUrl,
} from "./platform";
import { session } from "./session.svelte";

let host = $state(needsHost || canOpenByAddress ? savedHost() : "");
let busy = $derived(session.phase === "connecting");
let hostOk = $derived(!(needsHost || canOpenByAddress) || isValidHost(host));

onMount(() => {
  // Only the very first visit: an admin login in progress must not be replaced by a viewer.
  if (TARGET === "device" && session.phase === "idle") void session.view("ws");
});

function openByAddress() {
  if (!hostOk) return;
  // Top-level navigation to http:// is allowed from an HTTPS page; ws:// from it is not.
  window.location.assign(trackerPageUrl(host));
}

function submit(e: SubmitEvent) {
  e.preventDefault();
  if (busy) return;
  if (session.canWifi && hostOk) void session.view("ws", host);
  else if (session.canBluetooth) void session.view("ble");
}
</script>

<form class="card" onsubmit={submit}>
  <div class="brand">
    <span class="mark"><Logo size={44} /></span>
    <div>
      <h1 class="wordmark">Solvane</h1>
      <p class="meta">Solar tracker controller</p>
    </div>
  </div>
  {#if TARGET === "device"}
    <p class="state">
      <span class="dot" class:ok={busy}></span>{busy ? "Connecting to the tracker…" : "Not connected"}
    </p>
    {#if !busy}<button type="submit">Retry</button>{/if}
  {:else}
    {#if needsHost}
      <label for="host">Tracker address</label>
      <input
        id="host"
        type="text"
        inputmode="url"
        autocapitalize="none"
        spellcheck="false"
        bind:value={host}
        disabled={busy}
        aria-invalid={!hostOk}
        aria-describedby="host-hint"
      />
      <small id="host-hint"
        >192.168.4.1 on the tracker's own Wi-Fi, or its router address (shown on the admin
        dashboard). Use your PC's address and port 8080 for the PC viewer server.</small
      >
    {/if}
    {#if session.canWifi}
      <button type="submit" disabled={!hostOk || busy}>
        {busy ? "Connecting…" : "Open dashboard"}
      </button>
    {/if}
    {#if session.canBluetooth}
      <button
        type={session.canWifi ? "button" : "submit"}
        class={session.canWifi ? "secondary" : ""}
        disabled={busy}
        onclick={session.canWifi ? () => session.view("ble") : undefined}
      >
        Open over Bluetooth
      </button>
    {/if}
    {#if canOpenByAddress}
      {#if session.canBluetooth}<p class="or"><span>or over Wi-Fi</span></p>{/if}
      <label for="ip">Tracker IP address</label>
      <div class="row">
        <input
          id="ip"
          type="text"
          inputmode="url"
          autocapitalize="none"
          spellcheck="false"
          bind:value={host}
          aria-invalid={!hostOk}
          aria-describedby="ip-hint"
          onkeydown={(e) => {
            if (e.key === "Enter") {
              e.preventDefault();
              openByAddress();
            }
          }}
        />
        <button
          type="button"
          class={session.canBluetooth ? "secondary" : ""}
          disabled={!hostOk}
          onclick={openByAddress}>Open</button
        >
      </div>
      <small id="ip-hint"
        >Opens the tracker's own dashboard. Join the tracker's Wi-Fi and use 192.168.4.1, or use
        its address on your router's network.</small
      >
    {:else if !session.canWifi && !session.canBluetooth}
      <p class="note">
        This browser can't reach the tracker. Use Chrome or Edge for Bluetooth, or join the
        tracker's Wi-Fi and open http://192.168.4.1.
      </p>
    {/if}
  {/if}
  {#if session.error}<p class="error" role="alert">{session.error}</p>{/if}
  <p class="note">Anyone can view without a password. Admins log in from the dashboard.</p>
</form>

<style>
  form {
    display: flex;
    flex-direction: column;
    gap: 12px;
    width: calc(100% - 32px);
    max-width: 380px;
    margin: 14vh auto 0;
    padding: 28px;
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 12px;
    margin-bottom: 10px;
  }
  .mark {
    display: grid;
    place-items: center;
    width: 40px;
    height: 40px;
    color: var(--text);
  }
  h1 {
    font-size: 1.25rem;
  }
  .meta {
    margin: 0;
  }
  .state {
    display: flex;
    align-items: center;
    gap: 10px;
    margin: 0;
    padding: 12px 14px;
    background: var(--surface-2);
    border-radius: var(--radius-sm);
    font-size: 0.9rem;
  }
  label {
    font-size: 0.8rem;
    color: var(--muted);
  }
  small,
  .note {
    color: var(--faint);
    font-size: 0.78rem;
    margin: -4px 0 0;
  }
  .note {
    margin: 4px 0 0;
  }
  .row {
    display: flex;
    gap: 8px;
  }
  .row input {
    flex: 1;
    min-width: 0;
  }
  .or {
    display: flex;
    align-items: center;
    gap: 10px;
    margin: 4px 0 0;
    color: var(--faint);
    font-size: 0.78rem;
  }
  .or::before,
  .or::after {
    content: "";
    flex: 1;
    height: 1px;
    background: var(--line);
  }
  .error {
    color: var(--red);
    background: var(--red-soft);
    border-radius: 10px;
    padding: 8px 12px;
    margin: 0;
    font-size: 0.87rem;
  }
</style>
