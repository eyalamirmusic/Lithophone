// Runs on the Mac Studio, called by tools/remote.sh web-page: serves
// build-web/bin on a loopback port, opens index.html in headless Chrome with
// the flags eacp's launcher uses, and prints the page's console with real
// seconds since the load. Plain node, no packages.
//
//   node web-page.mjs <directory> <out prefix> <at,at,...> <WxH> [--profile | --no-webgpu | --no-isolation | --phone [touches...]] [-- game args...]
//
// Takes a picture at each time given, as <out prefix>-<at>.png, with the frame
// rate, the length of the frames and the memory up to there, and stops after
// the last. The query's arg values are the game's arguments: always pass --mute.
// --profile prints the slowest functions (link with --profiling-funcs for their
// names); --no-webgpu hides WebGPU from the page; --no-isolation serves without
// the headers threads need, as GitHub Pages does.
//
// --phone emulates a phone with a screen of <WxH> points, and prints requests for
// the pointer lock. Its touches are seconds since the load and an action, positions
// in points: 8:down:<finger>:x,y  8.1:move:<finger>:x,y  8.2:up:<finger>
// 8:cancel (every finger)  8:mouse:x,y  0:insets:top,left,bottom,right (the notch)

import {spawn} from 'node:child_process';
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';

const chromePath = process.env.CHROME
    ?? '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
const [directory, prefix, times, size, ...rest] = process.argv.slice(2);
const profiles = rest[0] === '--profile';
const isPhone = rest[0] === '--phone';
const gameArguments = rest.slice(rest.indexOf('--') + 1);
const touches = isPhone ? rest.slice(1, rest.indexOf('--')).map(step => step.split(':')) : [];
const [width, height] = size.split('x').map(Number);
const sleep = seconds => new Promise(done => setTimeout(done, seconds * 1000));

const types = {'.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm'};

// What a host has to have, under a path as on GitHub Pages; nothing else is served.
const site = '/Lithophone/';
const siteFiles = ['index.html', 'isolation.js', 'Lithophone.js', 'Lithophone.wasm'];
const isolation = {
    'Cross-Origin-Opener-Policy': 'same-origin',
    'Cross-Origin-Embedder-Policy': 'require-corp',
};

const server = http.createServer((request, response) =>
{
    const {pathname} = new URL(request.url, 'http://x');
    const name = pathname === site ? 'index.html' : pathname.replace(site, '');

    if (!siteFiles.includes(name))
    {
        if (pathname !== '/favicon.ico')
            print(`NOT FOUND ${pathname}`);

        return response.writeHead(404).end();
    }

    response.writeHead(200, {
        'Content-Type': types[path.extname(name)],
        ...(rest[0] === '--no-isolation' ? {} : isolation),
    });
    fs.createReadStream(path.join(directory, name)).pipe(response);
});
await new Promise(done => server.listen(0, '127.0.0.1', done));

const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'litho-page-'));
const chrome = spawn(chromePath, [
    '--headless=new', '--no-first-run', '--no-default-browser-check', '--mute-audio',
    '--disable-background-timer-throttling', '--disable-renderer-backgrounding',
    '--disable-backgrounding-occluded-windows', '--enable-unsafe-webgpu',
    '--enable-precise-memory-info', `--window-size=${width},${height}`,
    '--remote-debugging-port=0', `--user-data-dir=${profile}`, 'about:blank'],
    {stdio: ['ignore', 'ignore', 'pipe']});

async function stop(code)
{
    const gone = new Promise(done => chrome.once('exit', done));
    chrome.kill();
    await Promise.race([gone, sleep(5)]);
    server.close();
    fs.rmSync(profile, {recursive: true, force: true, maxRetries: 5});
    process.exit(code);
}

const port = await new Promise((done, fail) =>
{
    let text = '';
    chrome.stderr.on('data', chunk =>
    {
        text = (text + chunk).slice(-4000);
        const found = text.match(/127\.0\.0\.1:(\d+)\/devtools/);

        if (found)
            done(found[1]);
    });
    chrome.once('exit', () => fail(new Error('Chrome did not start')));
});

const pages = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
const socket = new WebSocket(pages.find(page => page.type === 'page').webSocketDebuggerUrl);
await new Promise(done => socket.addEventListener('open', done));

const waiting = new Map();
let nextId = 0;
let start = 0;
let errors = 0;

const call = (method, params = {}) => new Promise((done, fail) =>
{
    waiting.set(++nextId, {done, fail});
    socket.send(JSON.stringify({id: nextId, method, params}));
});

const print = text =>
    console.log(`${((performance.now() - start) / 1000).toFixed(2).padStart(7)}  ${text}`);

socket.addEventListener('message', event =>
{
    const message = JSON.parse(event.data);

    if (message.id)
    {
        const {done, fail} = waiting.get(message.id);
        waiting.delete(message.id);
        return message.error ? fail(new Error(message.error.message)) : done(message.result);
    }

    if (message.method === 'Runtime.consoleAPICalled')
    {
        const text = message.params.args.map(arg => arg.value ?? arg.description).join(' ');
        errors += message.params.type === 'error' ? 1 : 0;
        print(text.slice(0, 600));
    }

    if (message.method === 'Page.frameNavigated')
        print('loading the page');

    if (message.method === 'Runtime.exceptionThrown')
    {
        const details = message.params.exceptionDetails;
        ++errors;
        print(`EXCEPTION ${details.exception?.description ?? details.text}`);
    }
});

// Watches the page from inside: frames, the cover, the wasm's memory.
const watcher = `
    globalThis.watch = {frames: [], covered: null, busiest: 0};
    WebAssembly.Memory = new Proxy(WebAssembly.Memory, {
        construct: (Memory, args) => watch.memory = new Memory(...args)});
    const tick = now =>
    {
        watch.frames.push(now);
        const cover = document.getElementById('cover');
        if (!watch.covered && cover?.classList.contains('gone'))
            watch.covered = now;
        requestAnimationFrame(tick);
    };
    requestAnimationFrame(tick);`;

const phoneWatcher = `
    console.log('pointer: coarse', matchMedia('(pointer: coarse)').matches);
    for (const type of ['pointerdown', 'pointerup', 'pointercancel'])
        addEventListener(type, event => console.log(type, event.pointerType, event.pointerId), true);
    const requestPointerLock = Element.prototype.requestPointerLock;
    Element.prototype.requestPointerLock = function(...args)
    {
        console.log('POINTER LOCK requested');
        return requestPointerLock.apply(this, args);
    };`;

const fingers = new Map();

// Chrome wants every finger that is down, except in an end: the one lifted alone.
const pointOf = ([id, [x, y]]) => ({id, x, y});
const sendTouch = (type, touchPoints) =>
    call('Input.dispatchTouchEvent', {type, touchPoints});

const setFinger = (type, id, at) =>
{
    fingers.set(+id, at.split(',').map(Number));
    return sendTouch(type, [...fingers].map(pointOf));
};

const touchActions = {
    down: (id, at) => setFinger('touchStart', id, at),
    move: (id, at) => setFinger('touchMove', id, at),
    up: id =>
    {
        const lifted = pointOf([+id, fingers.get(+id)]);
        fingers.delete(+id);
        return sendTouch('touchEnd', [lifted]);
    },
    cancel: () => (fingers.clear(), sendTouch('touchCancel', [])),
    mouse: at =>
    {
        const [x, y] = at.split(',').map(Number);
        return call('Input.dispatchMouseEvent', {type: 'mouseMoved', x, y});
    },
    insets: sides =>
    {
        const [top, left, bottom, right] = sides.split(',').map(Number);
        return call('Emulation.setSafeAreaInsetsOverride', {insets: {top, left, bottom, right}});
    },
};

async function playTouches()
{
    for (const [at, action, ...details] of touches)
    {
        await sleep(Math.max(at - (performance.now() - start) / 1000, 0));
        print(`${action} ${details.join(' ')}`);
        await touchActions[action](...details);
    }
}

const evaluate = async expression =>
    (await call('Runtime.evaluate', {expression, returnByValue: true})).result.value;

try
{
    await call('Runtime.enable');
    await call('Page.enable');

    if (profiles)
    {
        await call('Profiler.enable');
        await call('Profiler.setSamplingInterval', {interval: 1000});
    }

    await call('Emulation.setDeviceMetricsOverride',
               {width, height, deviceScaleFactor: isPhone ? 3 : 1, mobile: isPhone});

    if (isPhone)
    {
        await call('Emulation.setTouchEmulationEnabled', {enabled: true, maxTouchPoints: 5});
        await call('Page.addScriptToEvaluateOnNewDocument', {source: phoneWatcher});
    }

    await call('Page.addScriptToEvaluateOnNewDocument', {source: watcher});

    if (rest[0] === '--no-webgpu')
        await call('Page.addScriptToEvaluateOnNewDocument',
                   {source: 'delete Navigator.prototype.gpu;'});

    if (profiles)
        await call('Profiler.start');

    const query = gameArguments.map(arg => `arg=${encodeURIComponent(arg)}`).join('&');
    start = performance.now();
    await call('Page.navigate',
               {url: `http://127.0.0.1:${server.address().port}${site}?${query}`});

    const touching = playTouches();
    touching.catch(() => {});

    for (const at of times.split(',').map(Number))
    {
        await sleep(Math.max(at - (performance.now() - start) / 1000, 0));

        const seen = await evaluate(`(() =>
        {
            const times = watch.frames.filter(time => time > (watch.covered ?? 0) + 1000);
            const gaps = times.slice(1).map((time, i) => time - times[i]).sort((a, b) => a - b);
            watch.frames = watch.frames.slice(-1);
            return {
                isIsolated: crossOriginIsolated,
                isCovered: !document.getElementById('cover').classList.contains('gone'),
                uncovered: watch.covered && (watch.covered / 1000).toFixed(2),
                status: document.getElementById('status').textContent,
                fps: gaps.length && (1000 * gaps.length / gaps.reduce((a, b) => a + b)).toFixed(1),
                median: gaps[gaps.length >> 1]?.toFixed(1),
                worst: gaps.at(-1)?.toFixed(1),
                wasmMB: watch.memory && watch.memory.buffer.byteLength >> 20,
                heapMB: performance.memory.usedJSHeapSize >> 20,
                canvases: [...document.querySelectorAll('canvas')]
                    .map(canvas => canvas.id + ' ' + canvas.width + 'x' + canvas.height),
            };
        })()`);
        print(`at ${at}: ${JSON.stringify(seen)}`);

        if (prefix !== '-')
        {
            const shot = await call('Page.captureScreenshot', {format: 'png'});
            fs.writeFileSync(`${prefix}-${at}.png`, Buffer.from(shot.data, 'base64'));
        }
    }

    await touching;

    if (profiles)
    {
        const {profile: samples} = await call('Profiler.stop');
        printProfile(samples);
    }
}
catch (error)
{
    print(`FAILED ${error.message}`);
    await stop(1);
}

print(`errors ${errors}`);
await stop(errors > 0 ? 1 : 0);

// The functions that took longest, by themselves and with what they called.
function printProfile({nodes, samples, timeDeltas})
{
    const byId = new Map(nodes.map(node => [node.id, {...node, self: 0}]));
    samples.forEach((id, index) => byId.get(id).self += timeDeltas[index] / 1e6);
    const self = new Map();
    const total = new Map();
    const add = (map, name, value) => map.set(name, (map.get(name) ?? 0) + value);

    const visit = (node, above) =>
    {
        const name = node.callFrame.functionName || `line ${node.callFrame.lineNumber}`;
        const isNew = !above.has(name);
        const inside = isNew ? new Set(above).add(name) : above;
        const time = (node.children ?? [])
            .reduce((sum, id) => sum + visit(byId.get(id), inside), node.self);
        add(self, name, node.self);

        if (isNew)
            add(total, name, time);

        return time;
    };
    visit(byId.get(nodes[0].id), new Set());

    for (const [title, map, count] of [['self', self, 25], ['total', total, 110]])
    {
        console.log(`-- ${title}`);
        [...map].sort((a, b) => b[1] - a[1]).slice(0, count)
            .forEach(([name, time]) => console.log(`${time.toFixed(2).padStart(7)} ${name.slice(0, 150)}`));
    }
}
