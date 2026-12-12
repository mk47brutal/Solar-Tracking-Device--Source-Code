// Theme choice. Stored on this device only (each phone, PC or browser keeps its own),
// applied as data-theme on <html>. "system" follows the operating system's light/dark setting.

export type ThemeId =
  | "light"
  | "dark"
  | "pastel"
  | "aurora"
  | "mono"
  | "graphite"
  | "midnight"
  | "arcade"
  | "volt";
export type Choice = ThemeId | "system";

export type ThemeInfo = {
  id: ThemeId;
  name: string;
  note: string;
  group: "Basic" | "Light" | "Dark";
};

export const THEMES: readonly ThemeInfo[] = [
  { id: "light", name: "Solar Light", note: "White cards, one green accent", group: "Basic" },
  { id: "dark", name: "Solar Dark", note: "Charcoal with green accent", group: "Basic" },
  { id: "pastel", name: "Pastel", note: "Misty blue and peach instrument tones", group: "Light" },
  { id: "aurora", name: "Aurora", note: "Frosted glass over a lilac wash", group: "Light" },
  { id: "mono", name: "Mono", note: "Grey soft UI with pill controls", group: "Light" },
  { id: "graphite", name: "Graphite", note: "Dark soft UI with mint accent", group: "Dark" },
  { id: "midnight", name: "Midnight", note: "Deep navy with indigo accent", group: "Dark" },
  { id: "arcade", name: "Arcade", note: "Purple panels, orange and lime", group: "Dark" },
  { id: "volt", name: "Volt", note: "Black with lime, like the Solvane site", group: "Dark" },
];

const KEY = "solar-theme";
const isChoice = (v: unknown): v is Choice => v === "system" || THEMES.some((t) => t.id === v);

/** The hosted site opens in its own look; the tracker page and the app follow the system. */
const DEFAULT_CHOICE: Choice = __TARGET__ === "pwa" ? "volt" : "system";

function stored(): Choice {
  try {
    const v = localStorage.getItem(KEY);
    return isChoice(v) ? v : DEFAULT_CHOICE;
  } catch {
    return DEFAULT_CHOICE;
  }
}

const darkQuery =
  typeof matchMedia === "function" ? matchMedia("(prefers-color-scheme: dark)") : undefined;

class Theme {
  choice = $state<Choice>(stored());
  #systemDark = $state(darkQuery?.matches ?? false);

  constructor() {
    darkQuery?.addEventListener("change", (e) => {
      this.#systemDark = e.matches;
      this.#apply();
    });
    this.#apply();
  }

  /** The theme actually shown. */
  get active(): ThemeId {
    return this.choice === "system" ? (this.#systemDark ? "dark" : "light") : this.choice;
  }

  set(choice: Choice): void {
    this.choice = choice;
    try {
      localStorage.setItem(KEY, choice);
    } catch {
      // Private mode or storage disabled: the theme still applies until the page closes.
    }
    this.#apply();
  }

  #apply(): void {
    if (typeof document === "undefined") return;
    const root = document.documentElement;
    root.dataset.theme = this.active;
    // Browser chrome (Android status bar, PWA title bar) follows the page background.
    const bg = getComputedStyle(root).getPropertyValue("--bg").trim();
    const meta = document.querySelector<HTMLMetaElement>('meta[name="theme-color"]');
    if (meta && bg) meta.content = bg;
  }
}

export const theme = new Theme();
