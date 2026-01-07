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
            --warning: #f9e2af;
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
            max-width: 700px;
            background: var(--surface);
            padding: 24px;
            border-radius: 16px;
            box-shadow: 0 10px 30px rgba(0,0,0,0.5);
        }
        h1 { margin-top: 0; color: var(--primary); }
        h2 { margin-top: 24px; font-size: 1.2rem; border-bottom: 1px solid #313244; padding-bottom: 8px; }
        h3 { margin-top: 16px; font-size: 1rem; color: var(--text); }
        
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
        button:disabled { opacity: 0.5; cursor: not-allowed; }
        
        .station-list { list-style: none; padding: 0; max-height: 300px; overflow-y: auto; }
        .station-item {
            background: #313244;
            margin-bottom: 8px;
            padding: 12px;
            border-radius: 8px;
            display: flex;
            justify-content: space-between;
            align-items: center;
        }
        .station-item.active { border: 2px solid var(--success); background: rgba(166, 227, 161, 0.1); }
        .station-item.active .station-name { color: var(--success); }
        .station-info { flex: 1; min-width: 0; }
        .station-name { font-weight: bold; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
        .station-meta { font-size: 0.8rem; color: #888; margin-top: 4px; }
        .station-btns { display: flex; gap: 4px; flex-shrink: 0; }
        .play-btn { background: var(--success); width: auto; padding: 6px 12px; font-size: 0.8rem; }
        .add-btn { background: var(--warning); color: #000; width: auto; padding: 6px 12px; font-size: 0.8rem; }
        .del-btn { background: #f38ba8; width: auto; padding: 6px 12px; font-size: 0.8rem; }
        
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
        .vol-btns button.muted {
            background: #f38ba8;
        }

        .search-row {
            display: flex;
            gap: 8px;
        }
        .search-row input {
            flex: 1;
        }
        .search-row button {
            width: auto;
            padding: 12px 20px;
        }

        .tabs {
            display: flex;
            gap: 8px;
            margin-bottom: 16px;
        }
        .tab {
            flex: 1;
            padding: 10px;
            background: #313244;
            border: none;
            color: var(--text);
            border-radius: 8px;
            cursor: pointer;
        }
        .tab.active {
            background: var(--primary);
            color: white;
        }

        .loading {
            text-align: center;
            padding: 20px;
            color: #888;
        }

        .country-select {
            display: flex;
            gap: 8px;
            margin-bottom: 8px;
        }
        .country-select select {
            flex: 1;
        }

        .save-btn { background: #fab387; color: #000; width: auto; padding: 6px 10px; font-size: 0.8rem; }
        .save-btn.saved { background: #a6e3a1; }

        .toast {
            position: fixed;
            bottom: 20px;
            left: 50%;
            transform: translateX(-50%);
            background: var(--success);
            color: #000;
            padding: 12px 24px;
            border-radius: 8px;
            font-weight: bold;
            opacity: 0;
            transition: opacity 0.3s;
            z-index: 1000;
        }
        .toast.show { opacity: 1; }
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
                <button id="mute-btn" onclick="toggleMute()">🔇</button>
                <button onclick="changeVolume(1)">+</button>
            </div>
        </div>

        <div class="card">
            <h2>🌐 Radio Browser - Find Stations</h2>
            
            <div class="tabs">
                <button class="tab active" onclick="switchTab('search')">Search</button>
                <button class="tab" onclick="switchTab('popular')">Popular</button>
                <button class="tab" onclick="switchTab('country')">By Country</button>
            </div>

            <div id="tab-search">
                <div class="search-row">
                    <input type="text" id="rb-search" placeholder="Search stations (e.g. jazz, rock, news...)">
                    <button onclick="searchRadioBrowser()">🔍</button>
                </div>
            </div>

            <div id="tab-popular" style="display:none;">
                <button onclick="loadPopularStations()">Load Top 20 Stations</button>
            </div>

            <div id="tab-country" style="display:none;">
                <div class="country-select">
                    <select id="rb-country">
                        <option value="">Select country...</option>
                        <option value="PL">Poland</option>
                        <option value="US">United States</option>
                        <option value="GB">United Kingdom</option>
                        <option value="DE">Germany</option>
                        <option value="FR">France</option>
                        <option value="ES">Spain</option>
                        <option value="IT">Italy</option>
                        <option value="RU">Russia</option>
                        <option value="UA">Ukraine</option>
                        <option value="BY">Belarus</option>
                        <option value="JP">Japan</option>
                        <option value="BR">Brazil</option>
                    </select>
                    <button onclick="loadByCountry()" style="width:auto;padding:12px 20px;">Load</button>
                </div>
            </div>

            <div id="rb-results" class="station-list"></div>
        </div>

        <div class="card">
            <h2>⭐ My Stations (Favorites)</h2>
            <div id="stations" class="station-list"></div>
            
            <h3>Add Manually</h3>
            <input type="text" id="new-name" placeholder="Station Name">
            <input type="text" id="new-url" placeholder="Stream URL">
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
            <h2>🌤️ Weather & Location</h2>
            <p id="location-info" style="color: var(--success); margin-bottom: 12px;">📍 Detecting location...</p>
            <input type="number" id="lat" placeholder="Latitude (e.g. 52.52)" step="0.01">
            <input type="number" id="lon" placeholder="Longitude (e.g. 13.41)" step="0.01">
            <button onclick="saveConfig()">Save Coordinates</button>
            <p style="font-size: 0.85em; color: #888; margin-top: 8px;">Location is auto-detected by IP. Override above if needed.</p>
        </div>
    </div>

    <div id="toast" class="toast"></div>

    <script>
        // Radio Browser API
        const RB_API = 'https://de1.api.radio-browser.info';
        let currentVolume = 8;
        let isMuted = false;
        let savedStations = []; // Track saved station URLs
        let currentPlayingIndex = -1; // Track currently playing station

        // Toast notification
        function showToast(message) {
            const toast = document.getElementById('toast');
            toast.textContent = message;
            toast.classList.add('show');
            setTimeout(() => toast.classList.remove('show'), 2000);
        }

        // Check if station is already saved
        function isStationSaved(url) {
            return savedStations.some(s => s.url === url);
        }

        // Tab switching
        function switchTab(tab) {
            document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
            document.querySelectorAll('[id^="tab-"]').forEach(t => t.style.display = 'none');
            event.target.classList.add('active');
            document.getElementById('tab-' + tab).style.display = 'block';
            document.getElementById('rb-results').innerHTML = '';
        }

        // Search Radio Browser
        async function searchRadioBrowser() {
            const query = document.getElementById('rb-search').value.trim();
            if (!query) return;
            
            document.getElementById('rb-results').innerHTML = '<div class="loading">Searching...</div>';
            
            try {
                const response = await fetch(`${RB_API}/json/stations/byname/${encodeURIComponent(query)}?limit=20&hidebroken=true`);
                const stations = await response.json();
                displayRadioBrowserResults(stations);
            } catch (e) {
                document.getElementById('rb-results').innerHTML = '<div class="loading">Error searching. Try again.</div>';
            }
        }

        // Load popular stations
        async function loadPopularStations() {
            document.getElementById('rb-results').innerHTML = '<div class="loading">Loading popular stations...</div>';
            
            try {
                const response = await fetch(`${RB_API}/json/stations/topvote/20?hidebroken=true`);
                const stations = await response.json();
                displayRadioBrowserResults(stations);
            } catch (e) {
                document.getElementById('rb-results').innerHTML = '<div class="loading">Error loading. Try again.</div>';
            }
        }

        // Load by country
        async function loadByCountry() {
            const country = document.getElementById('rb-country').value;
            if (!country) return;
            
            document.getElementById('rb-results').innerHTML = '<div class="loading">Loading stations...</div>';
            
            try {
                const response = await fetch(`${RB_API}/json/stations/bycountrycodeexact/${country}?limit=20&hidebroken=true&order=votes&reverse=true`);
                const stations = await response.json();
                displayRadioBrowserResults(stations);
            } catch (e) {
                document.getElementById('rb-results').innerHTML = '<div class="loading">Error loading. Try again.</div>';
            }
        }

        // Display Radio Browser results
        function displayRadioBrowserResults(stations) {
            const container = document.getElementById('rb-results');
            container.innerHTML = '';
            
            if (!stations || stations.length === 0) {
                container.innerHTML = '<div class="loading">No stations found</div>';
                return;
            }
            
            stations.forEach(st => {
                const url = st.url_resolved || st.url;
                if (!url) return;
                
                const div = document.createElement('div');
                div.className = 'station-item';
                
                const tags = st.tags ? st.tags.split(',').slice(0, 3).join(', ') : '';
                const country = st.country || '';
                const codec = st.codec || '';
                const bitrate = st.bitrate ? st.bitrate + 'kbps' : '';
                const meta = [country, codec, bitrate].filter(x => x).join(' • ');
                const isSaved = isStationSaved(url);
                const escapedName = st.name.replace(/'/g, "\\'").replace(/"/g, '&quot;');
                const escapedUrl = url.replace(/'/g, "\\'").replace(/"/g, '&quot;');
                
                div.innerHTML = `
                    <div class="station-info">
                        <div class="station-name">${st.name}</div>
                        <div class="station-meta">${meta}</div>
                    </div>
                    <div class="station-btns">
                        <button class="play-btn" onclick="playDirectUrl('${escapedName}', '${escapedUrl}')">▶</button>
                        <button class="save-btn ${isSaved ? 'saved' : ''}" onclick="addFromRB('${escapedName}', '${escapedUrl}', this)">${isSaved ? '✓' : '★'}</button>
                    </div>
                `;
                container.appendChild(div);
            });
        }

        // Play URL directly (without adding to list)
        function playDirectUrl(name, url) {
            fetch('/api/play-url', {
                method: 'POST',
                headers: {'Content-Type': 'application/json'},
                body: JSON.stringify({name: name, url: url})
            }).then(() => fetchStatus());
        }

        // Add station from Radio Browser to favorites
        function addFromRB(name, url, btn) {
            if (isStationSaved(url)) {
                showToast('Already in favorites!');
                return;
            }
            fetch('/api/add-station', {
                method: 'POST',
                headers: {'Content-Type': 'application/json'},
                body: JSON.stringify({name, url})
            }).then(() => {
                fetchStations();
                if (btn) {
                    btn.classList.add('saved');
                    btn.textContent = '✓';
                }
                showToast('★ Saved to favorites!');
            });
        }

        // Enter key for search
        document.addEventListener('DOMContentLoaded', () => {
            document.getElementById('rb-search').addEventListener('keypress', (e) => {
                if (e.key === 'Enter') searchRadioBrowser();
            });
        });

        // ESP32 API functions
        function fetchStatus() {
            fetch('/api/status').then(r => r.json()).then(data => {
                const muteStr = data.muted ? ' 🔇' : '';
                document.getElementById('status').innerText = `Volume: ${data.volume}${muteStr} | WiFi: ${data.rssi}dBm`;
                document.getElementById('now-playing').innerText = data.currentStation || "Stopped";
                currentVolume = data.volume;
                document.getElementById('vol-display').innerText = data.muted ? '🔇' : data.volume;
                document.getElementById('vol-slider').value = data.volume;
                
                // Update mute button state
                isMuted = data.muted;
                updateMuteButton();
                
                // Update active station highlight
                if (currentPlayingIndex !== data.currentIndex) {
                    currentPlayingIndex = data.currentIndex;
                    updateStationHighlight();
                }
                
                // Update location info
                if (data.city && data.country) {
                    document.getElementById('location-info').innerText = `📍 ${data.city}, ${data.country}`;
                }
                if (data.lat && data.lon) {
                    document.getElementById('lat').placeholder = `Latitude (current: ${data.lat.toFixed(2)})`;
                    document.getElementById('lon').placeholder = `Longitude (current: ${data.lon.toFixed(2)})`;
                }
            });
        }
        
        function updateMuteButton() {
            const btn = document.getElementById('mute-btn');
            if (isMuted) {
                btn.classList.add('muted');
                btn.textContent = '🔊';
            } else {
                btn.classList.remove('muted');
                btn.textContent = '🔇';
            }
        }
        
        function toggleMute() {
            fetch('/api/mute', {method:'POST'}).then(() => fetchStatus());
        }
        
        function updateStationHighlight() {
            document.querySelectorAll('#stations .station-item').forEach((item, idx) => {
                if (idx === currentPlayingIndex) {
                    item.classList.add('active');
                } else {
                    item.classList.remove('active');
                }
            });
        }

        function fetchStations() {
            fetch('/api/stations').then(r => r.json()).then(list => {
                savedStations = list; // Update saved stations for duplicate check
                const container = document.getElementById('stations');
                container.innerHTML = '';
                if (list.length === 0) {
                    container.innerHTML = '<div class="loading">No saved stations. Add from Radio Browser!</div>';
                    return;
                }
                list.forEach((st, idx) => {
                    const div = document.createElement('div');
                    div.className = 'station-item' + (idx === currentPlayingIndex ? ' active' : '');
                    div.innerHTML = `
                        <div class="station-info">
                            <div class="station-name">${st.name}</div>
                        </div>
                        <div class="station-btns">
                            <button class="play-btn" onclick="playStation(${idx})">▶</button>
                            <button class="del-btn" onclick="deleteStation(${idx})">✕</button>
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
