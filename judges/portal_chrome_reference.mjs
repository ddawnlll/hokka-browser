// ============================================================================
// portal_chrome_reference.mjs: capture the independent Wikipedia portal oracle
// ============================================================================
// WHY: Compare native Hokka against a real Chrome frame [M:I10] [M:H0].
// WHAT: Captures the unchanged file at a fixed light viewport through CDP.
// WHERE: Takes a staged fixture path; produces a full page-viewport PNG.
// INVARIANTS: Fresh profile, only local assets, no styles or DOM modifications.
// MONOGRAPH: [M:I10] [M:H0] [M:0.5.2§4a]
// ============================================================================
import { spawn } from 'node:child_process';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';
import { pathToFileURL } from 'node:url';

const [chrome, fixture, output] = process.argv.slice(2);
if (!chrome || !fixture || !output) {
    throw Error('Usage: node judges/portal_chrome_reference.mjs <chrome> <staged-fixture> <output.png>');
}
const profile = mkdtempSync(join(tmpdir(), 'hokka-portal-oracle-'));
const browser = spawn(chrome, [
    '--headless', `--user-data-dir=${profile}`, '--remote-debugging-pipe',
    '--lang=en-US', '--hide-scrollbars', '--force-color-profile=srgb',
], { stdio: ['ignore', 'ignore', 'inherit', 'pipe', 'pipe'] });
const exited = new Promise((resolve) => browser.once('exit', resolve));
const input = browser.stdio[4].setEncoding('utf8')[Symbol.asyncIterator]();
const timeout = setTimeout(() => browser.kill(), 25000);
let id = 0;
let sessionId;
let pending = '';

// Dispatches one CDP command at a time over the fresh browser's private pipe.
async function call(method, params = {}) {
    const thisId = ++id;
    browser.stdio[3].write(JSON.stringify({ id: thisId, sessionId, method, params }) + '\0');
    for (;;) {
        const end = pending.indexOf('\0');
        if (end < 0) {
            const { done, value } = await input.next();
            if (done) throw Error(`Chrome closed during ${method}`);
            pending += value;
            continue;
        }
        const response = JSON.parse(pending.slice(0, end));
        pending = pending.slice(end + 1);
        if (response.id !== thisId) continue;
        if (response.error) throw Error(`${method}: ${response.error.message}`);
        return response.result;
    }
}

try {
    const { targetId } = await call('Target.createTarget', { url: 'about:blank' });
    ({ sessionId } = await call('Target.attachToTarget', { targetId, flatten: true }));
    await call('Emulation.setDeviceMetricsOverride', { width: 1020, height: 800, deviceScaleFactor: 2, mobile: false });
    await call('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: 'light' }] });
    await call('Network.enable');
    await call('Network.setBlockedURLs', { urls: ['http://*', 'https://*'] });
    const { errorText } = await call('Page.navigate', { url: pathToFileURL(fixture).href });
    if (errorText) throw Error(errorText);
    for (let attempt = 0; ; attempt++) {
        const { result } = await call('Runtime.evaluate', {
            expression: `document.readyState === 'complete' &&
                document.querySelector('.central-featured-logo')?.naturalWidth === 200 &&
                matchMedia('(prefers-color-scheme: light)').matches &&
                innerWidth === 1020 && innerHeight === 800 && devicePixelRatio === 2`,
        });
        if (result.value) break;
        if (attempt === 39) throw Error('Portal globe or pinned viewport failed to load');
        await delay(250);
    }
    const { data } = await call('Page.captureScreenshot', { format: 'png', fromSurface: true });
    writeFileSync(output, Buffer.from(data, 'base64'));
} finally {
    clearTimeout(timeout);
    browser.kill();
    await exited;
    rmSync(profile, { recursive: true, force: true });
}
