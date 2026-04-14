const API_URL = 'http://localhost:8080';

// --- Sound Engine (Procedurally generated) ---
const audioCtx = new (window.AudioContext || window.webkitAudioContext)();
function playSound(type) {
    const osc = audioCtx.createOscillator();
    const gain = audioCtx.createGain();
    osc.connect(gain);
    gain.connect(audioCtx.destination);
    
    if (type === 'click') {
        osc.frequency.setValueAtTime(440, audioCtx.currentTime);
        osc.frequency.exponentialRampToValueAtTime(110, audioCtx.currentTime + 0.1);
        gain.gain.setValueAtTime(0.1, audioCtx.currentTime);
        gain.gain.exponentialRampToValueAtTime(0.01, audioCtx.currentTime + 0.1);
        osc.start();
        osc.stop(audioCtx.currentTime + 0.1);
    } else if (type === 'win') {
        osc.frequency.setValueAtTime(554.37, audioCtx.currentTime);
        osc.frequency.linearRampToValueAtTime(880, audioCtx.currentTime + 0.5);
        gain.gain.setValueAtTime(0.1, audioCtx.currentTime);
        gain.gain.exponentialRampToValueAtTime(0.01, audioCtx.currentTime + 0.5);
        osc.start();
        osc.stop(audioCtx.currentTime + 0.5);
    } else if (type === 'draw') {
        osc.frequency.setValueAtTime(220, audioCtx.currentTime);
        gain.gain.setValueAtTime(0.1, audioCtx.currentTime);
        gain.gain.exponentialRampToValueAtTime(0.01, audioCtx.currentTime + 0.3);
        osc.start();
        osc.stop(audioCtx.currentTime + 0.3);
    }
}

let gameState = {
    grid: ["   ", "   ", "   "],
    status: "Ongoing",
    currentPlayer: "Player 1",
    scores: {}
};

// --- Page Logic (Separation) ---

function prepareGame(mode) {
    playSound('click');
    const p1 = document.getElementById('p1-name').value || "Surfer 1";
    const p2 = (mode === 'PvAI') ? "NEO-AI" : (document.getElementById('p2-name').value || "Surfer 2");
    const diff = document.getElementById('ai-diff').value;

    const p2Container = document.getElementById('p2-container');
    const diffSelector = document.getElementById('difficulty-selector');
    
    // In PvP, we need P2 name. In PvAI, we need difficulty.
    if (mode === 'PvAI' && diffSelector.classList.contains('hidden')) {
        p2Container.classList.add('hidden');
        diffSelector.classList.remove('hidden');
        document.getElementById('start-btn').innerText = "START AI STRIKE";
        document.getElementById('start-btn').setAttribute('onclick', "prepareGame('PvAI')");
        document.getElementById('ai-btn').innerText = "BACK TO NAME";
        document.getElementById('ai-btn').setAttribute('onclick', "goBackToNames()");
        return;
    }
    
    // Save to session and redirect
    localStorage.setItem('ttt_mode', mode);
    localStorage.setItem('ttt_p1', p1);
    localStorage.setItem('ttt_p2', p2);
    localStorage.setItem('ttt_diff', diff);
    
    window.location.href = 'game.html';
}

function goBackToNames() {
    playSound('click');
    const p2Container = document.getElementById('p2-container');
    const diffSelector = document.getElementById('difficulty-selector');
    p2Container.classList.remove('hidden');
    diffSelector.classList.add('hidden');
    document.getElementById('start-btn').innerText = "START PLAYER VS PLAYER";
    document.getElementById('start-btn').setAttribute('onclick', "prepareGame('PvP')");
    document.getElementById('ai-btn').innerText = "START PLAYER VS AI BOT";
    document.getElementById('ai-btn').setAttribute('onclick', "prepareGame('PvAI')");
}

async function startGameFromSession() {
    const mode = localStorage.getItem('ttt_mode') || 'PvP';
    const p1 = localStorage.getItem('ttt_p1') || 'Surfer 1';
    const p2 = localStorage.getItem('ttt_p2') || 'Surfer 2';
    const diff = localStorage.getItem('ttt_diff') || 'Hard';

    const res = await fetch(`${API_URL}/reset`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ 
            mode: mode,
            p1: p1,
            p2: p2,
            difficulty: diff
        })
    });
    const data = await res.json();
    updateUI(data);
}

async function resetCurrentGame() {
    playSound('click');
    await startGameFromSession();
}

async function handleCell(index) {
    if (gameState.status !== "Ongoing") return;
    playSound('click');
    
    const res = await fetch(`${API_URL}/move`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ index: index })
    });
    const data = await res.json();
    
    if (data.error) {
        alert(data.error);
        return;
    }
    
    if (data.status.includes("Won")) playSound('win');
    else if (data.status === "Draw") playSound('draw');
    
    updateUI(data);
}

function updateUI(data) {
    gameState = data;
    const cells = document.querySelectorAll('.cell');
    if(!cells.length) return; // Not on game page
    
    const flatGrid = data.grid.join("");
    for (let i = 0; i < 9; i++) {
        const val = flatGrid[i];
        cells[i].innerText = val === " " ? "" : val;
        cells[i].className = 'cell' + (val === 'X' ? ' x' : val === 'O' ? ' o' : '');
    }
    
    const statusEl = document.getElementById('current-status');
    if (data.status === "Ongoing") {
        statusEl.innerText = `${data.currentPlayer}'s Turn`;
    } else {
        statusEl.innerText = data.status;
    }
}

function updateLeaderboard(scores) {
    const list = document.getElementById('score-list');
    if(!list) return;
    list.innerHTML = "";
    for (const [name, score] of Object.entries(scores)) {
        list.innerHTML += `
            <div class="score-item">
                <span>${name}</span>
                <span>${score} Wins</span>
            </div>
        `;
    }
}

function goHome() {
    playSound('click');
    window.location.href = 'index.html';
}

async function fetchStatus() {
    try {
        const res = await fetch(`${API_URL}/status`);
        const data = await res.json();
        updateUI(data);
        if(document.getElementById('score-list')) updateLeaderboard(data.scores);
    } catch (e) {
        console.log("Server waiting...");
    }
}

// Initialization on each page
if (window.location.pathname.includes('game.html')) {
    startGameFromSession();
} else {
    fetchStatus();
}
