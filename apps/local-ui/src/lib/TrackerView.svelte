<script lang="ts">
// Tracker control: where the panel points, where the light is, and manual steering.
import { fmt, light } from "./format";
import Instrument from "./Instrument.svelte";
import Joystick from "./Joystick.svelte";
import LightSensors from "./LightSensors.svelte";
import ModeCard from "./ModeCard.svelte";
import { session } from "./session.svelte";
import { compass, sunPosition } from "./sun";

type Props = { stale: boolean; now: number };
let { stale, now }: Props = $props();

let t = $derived(session.telemetry);
let l = $derived(light(t?.ldr));
let canDrive = $derived(session.phase === "connected" && t?.mode === "manual");
let sun = $derived(
  t?.lat === undefined || t?.lon === undefined ? undefined : sunPosition(now, t.lat, t.lon),
);
</script>

<div class="grid">
  <section class="card plane">
    <div class="card-head">
      <div>
        <h2 class="card-title">Panel position</h2>
        <span class="meta">Ring: panel now · amber line: pull from the light sensors</span>
      </div>
    </div>
    <Instrument pan={t?.pan} tilt={t?.tilt} light={l} {stale} />
    <dl class="readouts" class:stale-val={stale}>
      <div><dt class="label">Pan</dt><dd class="num">{fmt(t?.pan, 0)}<span class="unit">°</span></dd></div>
      <div><dt class="label">Tilt</dt><dd class="num">{fmt(t?.tilt, 0)}<span class="unit">°</span></dd></div>
      <div>
        <dt class="label">Tracking error</dt>
        <dd class="num">{l && !l.dark ? fmt(l.error * 100, 1) : "–"}<span class="unit">{l && !l.dark ? "%" : ""}</span></dd>
      </div>
      <div>
        <dt class="label">Sun az / el</dt>
        <dd class="num">
          {#if sun}
            {sun.azimuth.toFixed(0)}°<span class="unit">{compass(sun.azimuth)}</span>
            / {sun.elevation.toFixed(0)}°
          {:else}–{/if}
        </dd>
      </div>
    </dl>
    <p class="meta">
      {#if !sun}Set the tracker's location on the Device page to show the sun's position.
      {:else if sun.elevation < 0}The sun is below the horizon at the tracker's location.
      {:else}Sun azimuth (from north) and elevation for the saved location and this device's clock.{/if}
    </p>
  </section>

  <div class="side">
    <ModeCard {stale} admin />

    <section class="card manual">
      <div class="card-head">
        <h2 class="card-title">Manual control</h2>
        <span class="meta">{canDrive ? "Active" : "Locked"}</span>
      </div>
      <Joystick onmove={(x, y) => session.joy(x, y)} disabled={!canDrive} />
      <p class="meta hint">
        {canDrive
          ? "Drag or use the arrow keys. Let go to stop."
          : "Switch to Manual to steer the panel."}
      </p>
    </section>

    <section class="card">
      <div class="card-head">
        <h2 class="card-title">Light sensors</h2>
        <span class="meta">0 – 4095</span>
      </div>
      <LightSensors ldr={t?.ldr} {stale} />
    </section>

    <section class="card">
      <div class="card-head">
        <h2 class="card-title">Orientation</h2>
        <span class="meta">MPU6050 gyro</span>
      </div>
      {#if t?.pitch === undefined}
        <p class="meta none">No gyro detected. Wire the MPU6050 to SDA 21 / SCL 22.</p>
      {:else}
        <dl class="readouts two" class:stale-val={stale}>
          <div><dt class="label">Pitch</dt><dd class="num">{fmt(t.pitch, 1)}<span class="unit">°</span></dd></div>
          <div><dt class="label">Roll</dt><dd class="num">{fmt(t.roll, 1)}<span class="unit">°</span></dd></div>
        </dl>
      {/if}
    </section>
  </div>
</div>

<style>
  .grid {
    display: grid;
    grid-template-columns: minmax(0, 1.35fr) minmax(300px, 1fr);
    gap: 16px;
    align-items: start;
  }
  .side {
    display: flex;
    flex-direction: column;
    gap: 16px;
    min-width: 0;
  }
  .readouts {
    display: grid;
    grid-template-columns: repeat(4, minmax(0, 1fr));
    gap: 12px;
    margin: 18px 0 10px;
    padding-top: 14px;
    border-top: 1px solid var(--line);
  }
  .readouts.two {
    grid-template-columns: 1fr 1fr;
    margin: 0;
    padding: 0;
    border: none;
  }
  dd {
    margin: 3px 0 0;
    font-size: 1.35rem;
    font-weight: 600;
    white-space: nowrap;
  }
  .unit {
    font-size: 0.65em;
  }
  .plane > .meta {
    margin: 0;
  }
  .manual {
    display: flex;
    flex-direction: column;
    align-items: center;
  }
  .manual .card-head {
    align-self: stretch;
  }
  .hint {
    margin: 14px 0 0;
    text-align: center;
  }
  .none {
    margin: 0;
  }
  @media (max-width: 959px) {
    .grid {
      grid-template-columns: 1fr;
    }
  }
  @media (max-width: 639px) {
    .readouts {
      grid-template-columns: 1fr 1fr;
    }
  }
</style>
