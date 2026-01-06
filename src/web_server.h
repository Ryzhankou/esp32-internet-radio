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

        input {
            width: 100%;
            padding: 12px;
            margin: 8px 0;
            background: #313244;
            border: 1px solid #45475a;
            color: white;
            border-radius: 8px;
            box-sizing: border-box;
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
            <h2>Manage Stations</h2>
            <div id="stations" class="station-list"></div>
            
            <h3>Add New Station</h3>
            <input type="text" id="new-name" placeholder="Station Name (e.g. Lofi Hip Hop)">
            <input type="text" id="new-url" placeholder="Stream URL (e.g. http://stream.zeno.fm/...)">
            <button onclick="addStation()">Add Station</button>
        </div>

        <div class="card">
            <h2>🔊 Bluetooth Speaker</h2>
            <div id="bt-status" style="margin-bottom: 12px;">
                <span id="bt-state">Not connected</span>
                <span id="bt-device" style="color: var(--success); margin-left: 8px;"></span>
            </div>
            <div style="display: flex; gap: 8px; margin-bottom: 12px;">
                <button id="bt-scan-btn" onclick="btScan()" style="flex:1;">Scan Devices</button>
                <button id="bt-disconnect-btn" onclick="btDisconnect()" style="flex:1; background:#f38ba8; display:none;">Disconnect</button>
            </div>
            <div id="bt-devices" class="station-list"></div>
        </div>

        <div class="card">
            <h2>Weather Settings</h2>
            <input type="number" id="lat" placeholder="Latitude (e.g. 52.52)">
            <input type="number" id="lon" placeholder="Longitude (e.g. 13.41)">
            <button onclick="saveConfig()">Save Settings</button>
        </div>
    </div>

    <script>
        // API Interactions
        function fetchStatus() {
            fetch('/api/status').then(r => r.json()).then(data => {
                document.getElementById('status').innerText = `Volume: ${data.volume}% | WiFi: ${data.rssi}dBm`;
                document.getElementById('now-playing').innerText = data.currentStation || "Stopped";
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

        // Bluetooth functions
        function fetchBtStatus() {
            fetch('/api/bt/status').then(r => r.json()).then(data => {
                const stateEl = document.getElementById('bt-state');
                const deviceEl = document.getElementById('bt-device');
                const scanBtn = document.getElementById('bt-scan-btn');
                const disconnectBtn = document.getElementById('bt-disconnect-btn');
                
                if (data.connected) {
                    stateEl.innerText = 'Connected to:';
                    stateEl.style.color = 'var(--success)';
                    deviceEl.innerText = data.device;
                    scanBtn.style.display = 'none';
                    disconnectBtn.style.display = 'block';
                } else {
                    stateEl.innerText = data.scanning ? 'Scanning...' : 'Not connected';
                    stateEl.style.color = 'var(--text)';
                    deviceEl.innerText = '';
                    scanBtn.style.display = 'block';
                    scanBtn.disabled = data.scanning;
                    scanBtn.innerText = data.scanning ? 'Scanning...' : 'Scan Devices';
                    disconnectBtn.style.display = 'none';
                }
            });
        }

        function fetchBtDevices() {
            fetch('/api/bt/devices').then(r => r.json()).then(list => {
                const container = document.getElementById('bt-devices');
                container.innerHTML = '';
                list.forEach((name, idx) => {
                    const div = document.createElement('div');
                    div.className = 'station-item';
                    div.innerHTML = `
                        <span>🔈 ${name}</span>
                        <button class="play-btn" onclick="btConnect(${idx})">Connect</button>
                    `;
                    container.appendChild(div);
                });
            });
        }

        function btScan() {
            fetch('/api/bt/scan', {method:'POST'}).then(() => {
                fetchBtStatus();
                // Poll for devices during scan
                let pollCount = 0;
                const pollInterval = setInterval(() => {
                    fetchBtDevices();
                    fetchBtStatus();
                    pollCount++;
                    if (pollCount > 15) clearInterval(pollInterval);
                }, 2000);
            });
        }

        function btConnect(idx) {
            fetch(`/api/bt/connect?index=${idx}`, {method:'POST'}).then(() => {
                setTimeout(fetchBtStatus, 1000);
            });
        }

        function btDisconnect() {
            fetch('/api/bt/disconnect', {method:'POST'}).then(() => {
                fetchBtStatus();
                document.getElementById('bt-devices').innerHTML = '';
            });
        }

        // Init
        setInterval(fetchStatus, 3000);
        setInterval(fetchBtStatus, 5000);
        fetchStatus();
        fetchStations();
        fetchBtStatus();
        fetchBtDevices();
    </script>
</body>
</html>
)rawliteral";

void setupWebServer();
