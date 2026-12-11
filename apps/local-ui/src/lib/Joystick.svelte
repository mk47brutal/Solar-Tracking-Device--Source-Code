<script lang="ts">
// Pointer Events joystick. Emits normalized x/y in -1..1 (y up is positive).
// Always returns to zero on release, pointercancel, lost capture, blur or tab hide.
// Rate limiting to 20 Hz happens in the transport's JoyPump.
type Props = { onmove: (x: number, y: number) => void; disabled?: boolean };
let { onmove, disabled = false }: Props = $props();

let pad: HTMLDivElement;
let x = $state(0);
let y = $state(0);
let active = $state(false);
let pointerId: number | undefined;
const keys = new Set<string>();

function emit(nx: number, ny: number) {
  x = nx;
  y = ny;
  onmove(nx, ny);
}

function fromPointer(e: PointerEvent) {
  const r = pad.getBoundingClientRect();
  const radius = r.width / 2;
  let dx = (e.clientX - (r.left + radius)) / radius;
  let dy = -(e.clientY - (r.top + radius)) / radius;
  const len = Math.hypot(dx, dy);
  if (len > 1) {
    dx /= len;
    dy /= len;
  }
  // Small dead zone so a resting thumb does not creep.
  if (Math.hypot(dx, dy) < 0.08) dx = dy = 0;
  emit(dx, dy);
}

function release() {
  pointerId = undefined;
  active = false;
  keys.clear();
  emit(0, 0);
}

function down(e: PointerEvent) {
  if (disabled || pointerId !== undefined) return;
  pointerId = e.pointerId;
  pad.setPointerCapture(e.pointerId);
  active = true;
  fromPointer(e);
}

function move(e: PointerEvent) {
  if (e.pointerId === pointerId) fromPointer(e);
}

function end(e: PointerEvent) {
  if (e.pointerId === pointerId) release();
}

const KEY: Record<string, [number, number]> = {
  ArrowLeft: [-1, 0],
  ArrowRight: [1, 0],
  ArrowUp: [0, 1],
  ArrowDown: [0, -1],
};

function fromKeys() {
  let kx = 0;
  let ky = 0;
  for (const k of keys) {
    const d = KEY[k];
    if (d) {
      kx += d[0];
      ky += d[1];
    }
  }
  active = keys.size > 0;
  emit(kx * 0.5, ky * 0.5);
}

function keydown(e: KeyboardEvent) {
  if (disabled || !(e.key in KEY)) return;
  e.preventDefault();
  keys.add(e.key);
  fromKeys();
}

function keyup(e: KeyboardEvent) {
  if (!keys.delete(e.key)) return;
  fromKeys();
}

$effect(() => {
  const hidden = () => document.hidden && release();
  window.addEventListener("blur", release);
  document.addEventListener("visibilitychange", hidden);
  return () => {
    window.removeEventListener("blur", release);
    document.removeEventListener("visibilitychange", hidden);
    release();
  };
});

$effect(() => {
  if (disabled) release();
});
</script>

<div
  bind:this={pad}
  class="pad"
  class:active
  class:disabled
  role="slider"
  tabindex={disabled ? -1 : 0}
  aria-label="Pan and tilt joystick. Arrow keys move the panel."
  aria-valuemin={-100}
  aria-valuemax={100}
  aria-valuenow={Math.round(x * 100)}
  aria-valuetext={`pan ${Math.round(x * 100)}%, tilt ${Math.round(y * 100)}%`}
  aria-disabled={disabled}
  onpointerdown={down}
  onpointermove={move}
  onpointerup={end}
  onpointercancel={end}
  onlostpointercapture={end}
  onkeydown={keydown}
  onkeyup={keyup}
  onblur={release}
  oncontextmenu={(e) => e.preventDefault()}
>
  <span class="ring" aria-hidden="true"></span>
  <span class="tick n" aria-hidden="true">Up</span>
  <span class="tick s" aria-hidden="true">Down</span>
  <span class="tick w" aria-hidden="true">Left</span>
  <span class="tick e" aria-hidden="true">Right</span>
  <div class="knob" style:transform={`translate(${x * 80}%, ${-y * 80}%)`}></div>
</div>

<style>
  .pad {
    position: relative;
    width: min(70vw, 240px);
    aspect-ratio: 1;
    border-radius: 50%;
    background:
      linear-gradient(var(--line), var(--line)) center / 1px 100% no-repeat,
      linear-gradient(var(--line), var(--line)) center / 100% 1px no-repeat,
      var(--surface-2);
    border: 1px solid var(--line-strong);
    touch-action: none;
    user-select: none;
    -webkit-user-select: none;
    display: grid;
    place-items: center;
    cursor: grab;
    transition:
      border-color 150ms,
      opacity 200ms;
  }
  .ring {
    position: absolute;
    inset: 22%;
    border-radius: 50%;
    border: 1px dashed var(--line-strong);
    pointer-events: none;
  }
  .tick {
    position: absolute;
    font-size: 0.65rem;
    letter-spacing: 0.04em;
    text-transform: uppercase;
    color: var(--faint);
    pointer-events: none;
  }
  .n {
    top: 8px;
  }
  .s {
    bottom: 8px;
  }
  .w {
    left: 10px;
  }
  .e {
    right: 10px;
  }
  .pad:focus-visible {
    outline: 2px solid var(--accent);
    outline-offset: 4px;
  }
  .pad.active {
    cursor: grabbing;
    border-color: var(--accent);
  }
  .pad.disabled {
    opacity: 0.45;
    cursor: not-allowed;
  }
  .knob {
    width: 30%;
    aspect-ratio: 1;
    border-radius: 50%;
    background: var(--surface);
    border: 1px solid var(--line-strong);
    box-shadow:
      0 1px 2px rgb(0 0 0 / 0.08),
      0 6px 16px rgb(0 0 0 / 0.08);
    pointer-events: none;
    transition:
      transform 120ms ease-out,
      border-color 150ms;
  }
  .active .knob {
    border: 3px solid var(--accent);
  }
  .active .knob {
    transition: none;
  }
  @media (prefers-reduced-motion: reduce) {
    .knob {
      transition: none;
    }
  }
</style>
