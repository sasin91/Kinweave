// Stand in for a trusted Unreal server. These reactions illustrate the design.
const args = process.argv.slice(2);
const [player, action, override] = args;
const basket = ['gather', 'weave', 'score'].includes(action);
const validAction = basket ? args.length === 2 : ['retrieve', 'throw', 'kick'].includes(action) && args.length <= 3;
if (args.length && (!['p1', 'p2'].includes(player) || !validAction)) {
    console.error('Usage: node tools/play.mjs [p1|p2 throw|kick|retrieve [response]]');
    console.error('       node tools/play.mjs p1|p2 gather|weave|score');
    process.exit(2);
}

function reaction(creature) {
    if (action === 'retrieve') return creature.personality === 'playful' ? 'nudge' : 'inspect';
    return creature.personality === 'playful' || creature.memories.includes('inspect') ? 'chase' : 'ignore';
}

const port = process.env.KINWEAVE_PORT || '8787';
const socket = new WebSocket(`ws://127.0.0.1:${port}/api/clearing`);
let pending;
let done = false;
let acknowledged = false;
const timer = setTimeout(() => {
    console.error('Timed out. Check the latest snapshot before repeating a play.');
    socket.close();
}, 5000);

socket.onmessage = ({ data }) => {
    const frame = JSON.parse(data);
    if (frame.type === 'snapshot' && !pending && player) {
        const play = { player, action };
        if (basket) {
            console.log(`${player} · ${action} → First Basket`);
        } else {
            const creature = frame.state.creatures.find(c => c.player === player);
            play.creature = creature.id;
            play.response = override ?? reaction(creature);
            console.log(`${player} · ${action} → ${creature.id} · ${play.response}`);
        }
        pending = { type: 'observe', sequence: frame.next[player], play };
        socket.send(JSON.stringify(pending));
    } else if (frame.type === 'ack') {
        acknowledged = true;
        console.log(`Saved at revision ${frame.revision}${frame.duplicate ? ' (duplicate)' : ''}`);
        socket.send(JSON.stringify({ type: 'sync' }));
    } else if (frame.type === 'snapshot' && (!player || acknowledged)) {
        console.log(`Reedwake · revision ${frame.revision}`);
        console.log(`First Basket · ${frame.state.basket}`);
        for (const creature of frame.state.creatures) {
            const { id, player, personality, bond, memories } = creature;
            console.log(`${player} · ${id} (${personality}) · bond ${bond} · memories ${memories.join(', ') || 'none'}`);
        }
        done = true;
        socket.close();
    } else if (frame.type === 'error') {
        console.error(frame.code);
        done = true;
        process.exitCode = 1;
        socket.close();
    }
};
socket.onclose = () => {
    clearTimeout(timer);
    if (!done) {
        console.error('No result. Check the server and inspect the snapshot with node tools/play.mjs.');
        process.exitCode = 1;
    }
};
