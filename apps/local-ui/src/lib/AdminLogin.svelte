<script lang="ts">
import { PASS_MAX, PASS_MIN, USER_MAX } from "@solar/protocol";
import { session } from "./session.svelte";

type Props = { onclose: () => void };
let { onclose }: Props = $props();

let user = $state("");
let pass = $state("");
let dialog: HTMLDialogElement;
let ok = $derived(
  user.length >= 1 && user.length <= USER_MAX && pass.length >= PASS_MIN && pass.length <= PASS_MAX,
);

$effect(() => {
  session.loginError = undefined;
  dialog.showModal();
});

async function submit(e: SubmitEvent) {
  e.preventDefault();
  if (!ok || session.loggingIn) return;
  if (await session.adminLogin(user, pass)) {
    pass = "";
    onclose();
  }
}
</script>

<dialog bind:this={dialog} onclose={onclose} aria-labelledby="admin-title">
  <form onsubmit={submit}>
    <h2 id="admin-title">Admin login</h2>
    <label for="user">Username</label>
    <input
      id="user"
      type="text"
      autocomplete="username"
      autocapitalize="none"
      spellcheck="false"
      maxlength={USER_MAX}
      required
      bind:value={user}
      disabled={session.loggingIn}
    />
    <label for="pass">Password</label>
    <input
      id="pass"
      type="password"
      autocomplete="current-password"
      minlength={PASS_MIN}
      maxlength={PASS_MAX}
      required
      bind:value={pass}
      disabled={session.loggingIn}
    />
    {#if session.loginError}<p class="error" role="alert">{session.loginError}</p>{/if}
    <div class="row">
      <button type="button" class="secondary" onclick={() => dialog.close()}>Cancel</button>
      <button type="submit" disabled={!ok || session.loggingIn}>
        {session.loggingIn ? "Logging in…" : "Log in"}
      </button>
    </div>
    <p class="note">5 wrong tries lock login for 30 seconds.</p>
  </form>
</dialog>

<style>
  dialog {
    border: 1px solid var(--line);
    border-radius: 20px;
    background: var(--surface);
    color: var(--text);
    padding: 26px 26px 22px;
    width: min(360px, calc(100vw - 32px));
    box-sizing: border-box;
    box-shadow: 0 24px 60px rgb(0 0 0 / 0.14);
  }
  dialog::backdrop {
    background: rgb(20 24 22 / 0.32);
    backdrop-filter: blur(2px);
  }
  form {
    display: flex;
    flex-direction: column;
    gap: 8px;
  }
  h2 {
    margin: 0 0 10px;
    font-size: 1.2rem;
  }
  label {
    font-size: 0.8rem;
    color: var(--muted);
    margin-top: 4px;
  }
  .row {
    display: flex;
    gap: 8px;
    justify-content: flex-end;
    margin-top: 12px;
  }
  .error {
    color: var(--red);
    background: var(--red-soft);
    border-radius: 10px;
    padding: 8px 12px;
    margin: 4px 0 0;
    font-size: 0.87rem;
  }
  .note {
    color: var(--faint);
    font-size: 0.75rem;
    margin: 4px 0 0;
  }
</style>
