// Production entry of the web build. The glue loads the WASM core, installs the
// backend with setBackend() (bridge.ts), restores state and shows the start
// card (§5.9).
import { boot } from './boot';
import { startWeb } from './wasm/glue';

boot();
void startWeb({ test: import.meta.env.VITE_VSX7_TEST === '1' });

export { setBackend } from './bridge';
export { showStartCard, showFatalError } from './web/webstate.svelte';
