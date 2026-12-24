import assert from 'node:assert/strict';
import { execFileSync, spawn } from 'node:child_process';
import { once } from 'node:events';
import { mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { get as httpGet } from 'node:http';
import { createInterface } from 'node:readline';
import { setTimeout as sleep } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';

const web = new URL('../web/', import.meta.url);
const data = mkdtempSync(fileURLToPath(new URL('target/test-world-', web)));
const pip = { player: 'p1', creature: 'pip', action: 'throw', response: 'chase' };
const moss = { player: 'p2', creature: 'moss', action: 'retrieve', response: 'inspect' };
const chase = { ...moss, action: 'kick', response: 'chase' };
let server, address;

function pending(label) {
    const { promise, resolve, reject } = Promise.withResolvers();
    const timer = setTimeout(() => reject(new Error(`Timed out waiting for ${label}`)), 5000);
    return { promise: promise.finally(() => clearTimeout(timer)), resolve, reject };
}

async function start(expectFailure = false) {
    server = spawn(fileURLToPath(new URL('target/debug/clearing', web)), [], {
        cwd: data, stdio: ['ignore', 'pipe', expectFailure ? 'pipe' : 'inherit'],
        env: { ...process.env, KINWEAVE_DATA: data, KINWEAVE_PORT: '0' },
    });
    const ready = pending('server startup');
    server.once('error', ready.reject);
    server.once('exit', () => ready.reject(new Error('Server exited during startup')));
    createInterface({ input: server.stdout }).on('line', line => {
        const match = line.match(/^listening (127\.0\.0\.1:\d+)/);
        if (match) ready.resolve(match[1]);
    });
    address = await ready.promise;
}

async function stop(signal) {
    const exit = once(server, 'exit', { signal: AbortSignal.timeout(5000) });
    assert(server.kill(signal));
    assert.deepEqual(await exit, signal === 'SIGTERM' ? [0, null] : [null, 'SIGKILL']);
}

// One outstanding command per connection. Events may precede or follow its reply.
async function connect() {
    const socket = new WebSocket(`ws://${address}/api/clearing`);
    const events = [];
    let reply = pending('opening snapshot');
    socket.onclose = () => reply.reject(new Error('Socket closed before reply'));
    socket.onmessage = ({ data }) => {
        const frame = JSON.parse(data);
        if (frame.type === 'event') events.push(frame);
        else reply.resolve(frame);
    };
    async function request(command) {
        reply = pending(JSON.stringify(command));
        socket.send(JSON.stringify(command));
        return reply.promise;
    }
    const snapshot = await reply.promise;
    assert.equal(snapshot.type, 'snapshot');
    return {
        events, snapshot, request,
        sync: () => request({ type: 'sync' }),
        observe: (sequence, play) => request({ type: 'observe', sequence, play }),
        async close() {
            socket.close();
            await once(socket, 'close', { signal: AbortSignal.timeout(5000) });
        },
    };
}

function checkAck(ack, player, sequence, duplicate = false) {
    assert.equal(ack.type, 'ack', JSON.stringify(ack));
    assert.equal(ack.player, player);
    assert.equal(ack.sequence, sequence);
    assert.equal(ack.duplicate, duplicate);
}

async function checkEvents(a, b, count) {
    const timeout = AbortSignal.timeout(3000);
    while (a.events.length < count || b.events.length < count) await sleep(5, null, { signal: timeout });
    assert.equal(a.events.length, count);
    assert.deepEqual(a.events, b.events);
}

async function upgradeStatus(headers = {}) {
    const signal = AbortSignal.timeout(5000);
    const request = httpGet(`http://${address}/api/clearing`, {
        headers: {
            Connection: 'Upgrade', Upgrade: 'websocket', 'Sec-WebSocket-Version': '13',
            'Sec-WebSocket-Key': Buffer.from('0123456789abcdef').toString('base64'), ...headers,
        },
    });
    const [response] = await once(request, 'response', { signal });
    response.resume();
    return response.statusCode;
}

async function verify() {
    await start();
    const [a, b] = await Promise.all([connect(), connect()]);
    assert.deepEqual(a.snapshot, b.snapshot);
    assert.equal(a.snapshot.revision, 0);
    assert.equal((await a.request({ type: 'set_bond', bond: 99 })).code, 'invalid_command');
    assert.equal((await a.observe(1, { ...pip, creature: 'moss' })).code, 'wrong_creature');
    assert.equal((await b.observe(1, chase)).code, 'invalid_response');
    assert.equal((await a.observe(2, pip)).code, 'sequence_gap');

    const [first, second] = await Promise.all([a.observe(1, pip), b.observe(1, moss)]);
    checkAck(first, 'p1', 1);
    checkAck(second, 'p2', 1);
    assert.deepEqual([first.revision, second.revision].sort(), [1, 2]);
    await checkEvents(a, b, 2);
    assert.deepEqual(a.events.map(e => e.revision), [1, 2]);
    assert(a.events.every(e => e.event.bond_changed && e.event.bond === 1));

    await b.close();
    const retry = await a.observe(1, pip);
    checkAck(retry, 'p1', 1, true);
    assert.equal(retry.revision, first.revision);
    assert.equal((await a.observe(1, { ...pip, action: 'kick' })).code, 'sequence_conflict');
    checkAck(await a.observe(2, pip), 'p1', 2);
    assert.equal((await a.observe(1, pip)).code, 'stale_sequence');
    const rejoined = await connect();
    assert.equal(rejoined.snapshot.revision, 3);
    assert.deepEqual(rejoined.snapshot.next, { p1: 3, p2: 2 });
    assert.deepEqual(rejoined.snapshot.state.creatures.map(c => c.bond), [1, 1]);
    assert.deepEqual(await a.sync(), rejoined.snapshot);

    checkAck(await rejoined.observe(2, chase), 'p2', 2);
    await stop('SIGKILL');
    await start();
    const recovered = await connect();
    assert.equal(recovered.snapshot.revision, 4);
    assert.deepEqual(recovered.snapshot.state.creatures.map(c => c.bond), [1, 2]);
    checkAck(await recovered.observe(2, chase), 'p2', 2, true);
    assert.deepEqual(await recovered.sync(), recovered.snapshot);
    assert.deepEqual(recovered.events, []);
    await stop('SIGTERM');

    // Block creation of the temporary save file in this isolated world.
    await start(true);
    const writer = await connect();
    const staging = `${data}/reedwake-v1.tmp`;
    mkdirSync(staging);
    const exit = once(server, 'exit', { signal: AbortSignal.timeout(5000) });
    const result = await writer.observe(3, pip).catch(() => null);
    assert.deepEqual(await exit, [1, null]);
    assert(result === null || result.code === 'unavailable');
    assert.deepEqual(writer.events, []);
    rmSync(staging, { recursive: true });
    await start();
    assert.equal(await upgradeStatus({ Origin: 'https://example.com' }), 403);
    assert.equal(await upgradeStatus({ Origin: 'http://127.0.0.1' }), 403);
    assert.equal(await upgradeStatus({ Origin: 'https://example.com', 'X-Kinweave-Server': 'reedwake' }), 403);
    const sessions = await Promise.all(Array.from({ length: 64 }, connect));
    assert.deepEqual(sessions[0].snapshot, recovered.snapshot);
    assert.equal(await upgradeStatus(), 503);
    await stop('SIGTERM');

    await start();
    const sense = await connect();
    const { next } = sense.snapshot;
    const pipSense = { player: 'p1', creature: 'pip', action: 'throw', response: 'sense_current' };
    const pipSenseKick = { ...pipSense, action: 'kick' };
    const pipSenseRetrieve = { ...pipSense, action: 'retrieve' };
    const mossSenseRetrieve = { player: 'p2', creature: 'moss', action: 'retrieve', response: 'sense_current' };
    checkAck(await sense.observe(next.p1, pipSense), 'p1', next.p1);
    checkAck(await sense.observe(next.p1 + 1, pipSenseKick), 'p1', next.p1 + 1);
    assert.equal((await sense.observe(next.p1 + 2, pipSenseRetrieve)).code, 'invalid_response');
    checkAck(await sense.observe(next.p2, mossSenseRetrieve), 'p2', next.p2);
    await checkEvents(sense, sense, 3);
    assert.deepEqual(
        sense.events.map(e => [e.play.creature, e.play.response, e.event.bond_changed, e.event.bond]),
        [
            ['pip', 'sense_current', true, 2],
            ['pip', 'sense_current', false, 2],
            ['moss', 'sense_current', true, 3],
        ],
    );
    await stop('SIGTERM');
    console.log('Passed concurrent play, rejection, retries, reconnection, crash and write recovery, session cap, sense_current and shutdown.');
}

async function verifyBasket() {
    await start();
    const [a, b] = await Promise.all([connect(), connect()]);
    const { state, next, revision } = a.snapshot;
    const score = { player: 'p1', action: 'score' };
    assert.equal(state.basket, 'empty');
    assert.equal((await a.observe(next.p1, score)).code, 'invalid_basket_stage');
    assert.equal((await a.observe(next.p1, { player: 'p1', action: 'weave' })).code, 'invalid_basket_stage');
    assert.equal((await a.observe(next.p1, { ...pip, action: 'gather' })).code, 'invalid_command');

    // Both seats saw an empty basket. The other gatherer can still weave with the same sequence.
    const [one, two] = await Promise.all([
        a.observe(next.p1, { player: 'p1', action: 'gather' }),
        b.observe(next.p2, { player: 'p2', action: 'gather' }),
    ]);
    const [gatherer, weaver, ack, rejected] = one.type === 'ack' ? ['p1', 'p2', one, two] : ['p2', 'p1', two, one];
    checkAck(ack, gatherer, next[gatherer]);
    assert.equal(rejected.code, 'invalid_basket_stage');
    const gather = { player: gatherer, action: 'gather' };
    const weave = { player: weaver, action: 'weave' };
    await checkEvents(a, b, 1);
    assert.deepEqual(a.events[0], { type: 'event', revision: revision + 1, play: gather, event: { basket: 'gathered' } });
    await stop('SIGKILL');

    await start();
    const [visitor, partner] = await Promise.all([connect(), connect()]);
    assert.deepEqual(visitor.snapshot.state, { ...state, basket: 'gathered' });
    assert.deepEqual(visitor.snapshot.next, { ...next, [gatherer]: next[gatherer] + 1 });
    checkAck(await visitor.observe(next[gatherer], gather), gatherer, next[gatherer], true);
    assert.equal((await visitor.observe(visitor.snapshot.next.p1, score)).code, 'invalid_basket_stage');
    checkAck(await partner.observe(next[weaver], weave), weaver, next[weaver]);
    await checkEvents(visitor, partner, 1);
    assert.deepEqual(visitor.events[0], { type: 'event', revision: revision + 2, play: weave, event: { basket: 'woven' } });
    await stop('SIGTERM');

    await start();
    const returned = await connect();
    assert.deepEqual(returned.snapshot.state, { ...state, basket: 'woven' });
    assert.equal(returned.snapshot.revision, revision + 2);
    checkAck(await returned.observe(next[weaver], weave), weaver, next[weaver], true);
    assert.equal((await returned.observe(next[weaver] + 1, weave)).code, 'invalid_basket_stage');
    assert.deepEqual(await returned.sync(), returned.snapshot);
    assert.deepEqual(returned.events, []);

    // The throw and the ball entering the basket are separate observations.
    const spectator = await connect();
    const shot = returned.snapshot.next.p1;
    checkAck(await returned.observe(shot, pip), 'p1', shot);
    checkAck(await returned.observe(shot + 1, score), 'p1', shot + 1);
    await checkEvents(returned, spectator, 2);
    assert.deepEqual(returned.events[0].play, pip);
    assert.deepEqual(returned.events[1], { type: 'event', revision: revision + 4, play: score, event: { basket: 'scored' } });
    await stop('SIGKILL');

    await start();
    const home = await connect();
    assert.deepEqual(home.snapshot.state, { ...state, basket: 'scored' });
    assert.equal(home.snapshot.revision, revision + 4);
    checkAck(await home.observe(shot + 1, score), 'p1', shot + 1, true);
    assert.equal((await home.observe(shot + 2, score)).code, 'invalid_basket_stage');
    assert.deepEqual(await home.sync(), home.snapshot);
    assert.deepEqual(home.events, []);
    await stop('SIGTERM');
    console.log('Passed First Basket contention, handoff, shot, restart at each step and retries without bond changes.');
}

async function get(path) {
    const response = await fetch(`http://${address}${path}`, { signal: AbortSignal.timeout(2000) });
    assert.equal(response.status, 200);
    return response.text();
}

async function timed(samples, operation) {
    const begin = performance.now();
    const result = await operation();
    samples.push(performance.now() - begin);
    return result;
}

function cpuTicks() {
    const fields = readFileSync(`/proc/${server.pid}/stat`, 'utf8').split(' ');
    return Number(fields[13]) + Number(fields[14]);
}

function latency(samples) {
    const sorted = samples.toSorted((a, b) => a - b);
    const quantile = p => Number(sorted[Math.ceil(sorted.length * p) - 1].toFixed(2));
    return { count: samples.length, p50_ms: quantile(.50), p95_ms: quantile(.95), max_ms: quantile(1) };
}

async function load() {
    await start();
    const [a, b] = await Promise.all([connect(), connect()]);
    const { revision, next } = a.snapshot;
    const acknowledgements = [], health = [];
    const hz = Number(execFileSync('getconf', ['CLK_TCK']));
    await get('/up');
    const cpu = cpuTicks();
    const startTime = performance.now();
    for (let i = 0; i < 50; i++) {
        const [p, m] = await Promise.all([
            timed(acknowledgements, () => a.observe(next.p1 + i, pip)),
            timed(acknowledgements, () => b.observe(next.p2 + i, chase)),
            timed(health, () => get('/up')),
        ]);
        checkAck(p, 'p1', next.p1 + i);
        checkAck(m, 'p2', next.p2 + i);
        await sleep(startTime + 100 * (i + 1) - performance.now());
    }
    const elapsed = performance.now() - startTime;
    const corePercent = 100 * (cpuTicks() - cpu) / hz / (elapsed / 1000);
    const status = readFileSync(`/proc/${server.pid}/status`, 'utf8');
    const peakKiB = Number(status.match(/^VmHWM:\s+(\d+)/m)[1]);
    const metrics = JSON.parse(await get('/api/metrics'));
    assert(metrics.ticks > 0 && metrics.max_drift_us >= 0 && metrics.missed_ticks >= 0);
    await checkEvents(a, b, 100);
    assert.equal((await a.sync()).revision, revision + 100);
    assert(a.events.every(e => !e.event.bond_changed));
    await stop('SIGTERM');
    console.log({
        elapsed_ms: Math.round(elapsed), cpu_percent_one_core: Number(corePercent.toFixed(2)),
        peak_rss_mib: Number((peakKiB / 1024).toFixed(2)), ...metrics,
        acknowledgement: latency(acknowledgements), health: latency(health),
    });
}

try {
    await verify();
    if (process.argv.includes('--load')) await load();
    await verifyBasket();
} finally {
    if (server?.pid && server.exitCode === null && server.signalCode === null) {
        server.kill('SIGKILL');
        await once(server, 'exit', { signal: AbortSignal.timeout(5000) });
    }
    rmSync(data, { recursive: true, force: true });
}
