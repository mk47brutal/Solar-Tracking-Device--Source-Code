<script lang="ts">
// Hardware health at a glance. Every state comes from live telemetry; parts the board does
// not report (battery, for example) are not listed rather than guessed.
import { fmt, type Level, light, moving, signal } from "./format";
import { session } from "./session.svelte";

type Props = { stale: boolean };
let { stale }: Props = $props();

type Item = { name: string; state: string; level: Level };

let items = $derived.by((): Item[] => {
  const t = session.telemetry;
  const lost = session.phase === "lost";
  const l = light(t?.ldr);
  const servo = (key: "pan" | "tilt"): Item => {
    const m = moving(session.history, key);
    return {
      name: key === "pan" ? "Pan servo" : "Tilt servo",
      state: lost || stale ? "Unknown" : m === undefined ? "No data" : m ? "Moving" : "Idle",
      level: lost || stale ? "off" : m ? "ok" : "off",
    };
  };
  const sig = signal(t?.rssi);
  const list: Item[] = [
    {
      name: "ESP32",
      state: lost ? "Disconnected" : stale ? "Not responding" : "Connected",
      level: lost ? "bad" : stale ? "warn" : "ok",
    },
    { name: "Wi-Fi", state: sig.text, level: sig.level },
    {
      name: "Light sensors",
      state: !l ? "No data" : l.dark ? "Dark, holding" : "Normal",
      level: !l ? "off" : l.dark ? "warn" : "ok",
    },
    {
      name: "Gyro (MPU6050)",
      state: t?.pitch === undefined ? "Not detected" : "Normal",
      level: t?.pitch === undefined ? "warn" : "ok",
    },
    servo("pan"),
    servo("tilt"),
    {
      name: "Chip temperature",
      state: t?.chip === undefined ? "Not reported" : `${fmt(t.chip, 0)} °C`,
      level: t?.chip === undefined ? "off" : t.chip > 80 ? "bad" : t.chip > 65 ? "warn" : "ok",
    },
  ];
  // Without fresh data nothing but the link itself is known to be healthy.
  return lost || stale ? list.map((it, k) => (k === 0 ? it : { ...it, level: "off" })) : list;
});
</script>

<ul>
  {#each items as it (it.name)}
    <li>
      <span class="dot {it.level}"></span>
      <span class="name">{it.name}</span>
      <span class="state {it.level}">{it.state}</span>
    </li>
  {/each}
</ul>

<style>
  ul {
    list-style: none;
    margin: 0;
    padding: 0;
  }
  li {
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 11px 0;
    border-top: 1px solid var(--line);
    font-size: 0.9rem;
  }
  li:first-child {
    border-top: none;
    padding-top: 2px;
  }
  .name {
    flex: 1;
  }
  .state {
    color: var(--muted);
    font-size: 0.85rem;
  }
  .state.warn {
    color: var(--amber);
  }
  .state.bad {
    color: var(--red);
  }
</style>
