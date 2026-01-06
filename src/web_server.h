#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>

extern WebServer server;

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ESP32 Radio Manager</title>
    <style>
        :root {
            --primary: #6366f1;
            --surface: #1e1e2e;
            --background: #11111b;
            --text: #cdd6f4;
            --success: #a6e3a1;
        }
        body {
            font-family: 'Segoe UI', sans-serif;
            background: var(--background);
            color: var(--text);
            margin: 0;
            padding: 20px;
            display: flex;
            justify-content: center;
        }
        .container {
            width: 100%;
            max-width: 600px;
            background: var(--surface);
            padding: 24px;
            border-radius: 16px;
            box-shadow: 0 10px 30px rgba(0,0,0,0.5);
        }
        h1 { margin-top: 0; color: var(--primary); }
        h2 { margin-top: 24px; font-size: 1.2rem; border-bottom: 1px solid #313244; padding-bottom: 8px; }
        
        .card {
            background: rgba(255,255,255,0.05);
            padding: 16px;
            border-radius: 12px;
            margin-bottom: 16px;
        }

        input[type="text"], input[type="number"] {
            width: 100%;
            padding: 12px;
            margin: 8px 0;
            background: #313244;
            border: 1px solid #45475a;
            color: white;
            border-radius: 8px;
            box-sizing: border-box;
        }

        input[type="range"] {
            width: 100%;
            margin: 8px 0;
            accent-color: var(--primary);
        }

        select {
            width: 100%;
            padding: 12px;
            margin: 8px 0;
            background: #313244;
            border: 1px solid #45475a;
            color: white;
            border-radius: 8px;
        }

        button {
            width: 100%;
            padding: 12px;
            background: var(--primary);
            color: white;
            border: none;
            border-radius: 8px;
            font-weight: bold;
            cursor: pointer;
            transition: opacity 0.2s;
        }
        button:hover { opacity: 0.9; }
        
        .station-list { list-style: none; padding: 0; }
        .station-item {
            background: #313244;
            margin-bottom: 8px;
            padding: 12px;
            border-radius: 8px;
            display: flex;
            justify-content: space-between;
            align-items: center;
        }
        .station-item.active { border: 1px solid var(--success); }
        .play-btn { background: var(--success); width: auto; padding: 6px 12px; font-size: 0.8rem; }
        .del-btn { background: #f38ba8; width: auto; padding: 6px 12px; margin-left: 8px; font-size: 0.8rem; }
        
        .volume-display {
            text-align: center;
            font-size: 2rem;
            color: var(--primary);
            margin: 8px 0;
        }
        .vol-btns {
            display: flex;
            gap: 8px;
        }
        .vol-btns button {
            flex: 1;
            font-size: 1.5rem;
            padding: 8px;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>📻 Internet Radio</h1>
        
        <div class="card">
            <h2>Current Status</h2>
            <div id="status">Loading...</div>
            <div id="now-playing" style="margin-top:8px; color:var(--primary);"></div>
        </div>

        <div class="card">
            <h2>🔊 Volume</h2>
            <div class="volume-display" id="vol-display">--</div>
            <input type="range" id="vol-slider" min="0" max="21" value="8" oninput="setVolume(this.value)">
            <div class="vol-btns">
                <button onclick="changeVolume(-1)">−</button>
                <button onclick="changeVolume(1)">+</button>
            </div>
        </div>

        <div class="card">
            <h2>Manage Stations</h2>
            <div id="stations" class="station-list"></div>
            
            <h3>Add New Station</h3>
            <input type="text" id="new-name" placeholder="Station Name (e.g. Lofi Hip Hop)">
            <input type="text" id="new-url" placeholder="Stream URL (e.g. http://stream.zeno.fm/...)">
            <button onclick="addStation()">Add Station</button>
        </div>

        <div class="card">
            <h2>⚙️ Display Settings</h2>
            <label>Screen Rotation:</label>
            <select id="rotation" onchange="setRotation(this.value)">
                <option value="0">0° (Portrait)</option>
                <option value="1">90° (Landscape)</option>
                <option value="2">180° (Portrait Inverted)</option>
                <option value="3">270° (Landscape Inverted)</option>
            </select>
        </div>

        <div class="card">
            <h2>🌤️ Weather Settings</h2>
            <input type="number" id="lat" placeholder="Latitude (e.g. 52.52)" step="0.01">
            <input type="number" id="lon" placeholder="Longitude (e.g. 13.41)" step="0.01">
            <button onclick="saveConfig()">Save Settings</button>
        </div>
    </div>

    <script>
        let currentVolume = 8;

        function fetchStatus() {
            fetch('/api/status').then(r => r.json()).then(data => {
                document.getElementById('status').innerText = `Volume: ${data.volume} | WiFi: ${data.rssi}dBm`;
                document.getElementById('now-playing').innerText = data.currentStation || "Stopped";
                currentVolume = data.volume;
                document.getElementById('vol-display').innerText = data.volume;
                document.getElementById('vol-slider').value = data.volume;
            });
        }

        function fetchStations() {
            fetch('/api/stations').then(r => r.json()).then(list => {
                const container = document.getElementById('stations');
                container.innerHTML = '';
                list.forEach((st, idx) => {
                    const div = document.createElement('div');
                    div.className = 'station-item';
                    div.innerHTML = `
                        <span>${st.name}</span>
                        <div>
                            <button class="play-btn" onclick="playStation(${idx})">Play</button>
                            <button class="del-btn" onclick="deleteStation(${idx})">X</button>
                        </div>
                    `;
                    container.appendChild(div);
                });
            });
        }

        function fetchRotation() {
            fetch('/api/rotation').then(r => r.json()).then(data => {
                document.getElementById('rotation').value = data.rotation;
            });
        }

        function setVolume(val) {
            currentVolume = parseInt(val);
            document.getElementById('vol-display').innerText = val;
            fetch(`/api/volume?value=${val}`, {method:'POST'});
        }

        function changeVolume(delta) {
            let newVol = Math.max(0, Math.min(21, currentVolume + delta));
            document.getElementById('vol-slider').value = newVol;
            setVolume(newVol);
        }

        function setRotation(val) {
            fetch(`/api/rotation?value=${val}`, {method:'POST'});
        }

        function addStation() {
            const name = document.getElementById('new-name').value;
            const url = document.getElementById('new-url').value;
            if(!name || !url) return alert('Fill both fields');
            
            fetch('/api/add-station', {
                method: 'POST',
                headers: {'Content-Type': 'application/json'},
                body: JSON.stringify({name, url})
            }).then(() => {
                document.getElementById('new-name').value = '';
                document.getElementById('new-url').value = '';
                fetchStations();
            });
        }

        function playStation(idx) {
            fetch(`/api/play?index=${idx}`, {method:'POST'}).then(fetchStatus);
        }

        function deleteStation(idx) {
            if(confirm('Delete?')) fetch(`/api/delete-station?index=${idx}`, {method:'POST'}).then(fetchStations);
        }

        function saveConfig() {
            const lat = document.getElementById('lat').value;
            const lon = document.getElementById('lon').value;
            fetch('/api/save-config', {
                 method: 'POST',
                 headers: {'Content-Type': 'application/json'},
                 body: JSON.stringify({lat, lon})
            }).then(() => alert('Saved'));
        }

        // Init
        setInterval(fetchStatus, 3000);
        fetchStatus();
        fetchStations();
        fetchRotation();
    </script>
</body>
</html>
)rawliteral";

void setupWebServer();
