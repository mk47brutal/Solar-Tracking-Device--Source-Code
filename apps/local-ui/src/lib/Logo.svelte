<script lang="ts">
// Solvane symbol: sky arc, sun and a tilted panel on its post. The panel takes the theme's
// text colour so the mark stays visible on dark themes.
type Props = { size?: number };
let { size = 28 }: Props = $props();
</script>

<svg width={size} height={size} viewBox="4 10 56 44" role="img" aria-label="Solvane">
  <g fill="none" stroke="#12925E" stroke-width="5">
    <path d="M10 38A22 22 0 0 1 37.21 16.63" />
    <path d="M52.15 29.16A22 22 0 0 1 54 38" />
  </g>
  <circle cx="46.14" cy="21.15" r="7" fill="#F4B740" />
  <g fill="currentColor">
    <g transform="translate(32 38) rotate(40)">
      <rect x="-13" y="-2.5" width="7.67" height="5" />
      <rect x="-3.83" y="-2.5" width="7.66" height="5" />
      <rect x="5.33" y="-2.5" width="7.67" height="5" />
    </g>
    <polygon points="30,42.1 34,45.45 34,51 30,51" />
  </g>
</svg>
