'use strict';

const $ = (id) => document.getElementById(id);
const map = L.map('map');
L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
  maxZoom: 19,
  attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> contributors',
}).addTo(map);

const routeLayer = L.layerGroup().addTo(map);
let markers = [];
let bounds = null;
let latestRequest = 0;

function setStatus(text, isError = false) {
  $('status').textContent = text;
  $('status').classList.toggle('error', isError);
}

function formatDuration(ms) {
  const minutes = Math.round(ms / 60000);
  if (minutes < 1) return '< 1 min';
  if (minutes < 60) return `${minutes} min`;
  return `${Math.floor(minutes / 60)} h ${minutes % 60} min`;
}

function formatLength(m) {
  return m < 1000 ? `${Math.round(m)} m` : `${(m / 1000).toFixed(1)} km`;
}

function formatTime(us) {
  return us < 1000 ? `${us.toFixed(0)} µs` : `${(us / 1000).toFixed(1)} ms`;
}

function addMarker(latlng) {
  const letter = markers.length === 0 ? 'A' : 'B';
  const marker = L.marker(latlng, {
    draggable: true,
    title: letter === 'A' ? 'Start' : 'Destination',
    icon: L.divIcon({ className: 'pin', html: letter, iconSize: [28, 28] }),
  }).addTo(map);
  marker.on('dragend', () => updateRoute());
  markers.push(marker);
}

function hideRoute() {
  latestRequest += 1; // ignore answers still on their way
  routeLayer.clearLayers();
  $('result').hidden = true;
}

function clearAll() {
  hideRoute();
  markers.forEach((marker) => marker.remove());
  markers = [];
  $('clear').disabled = true;
  setStatus('Click the map to choose a start.');
}

async function updateRoute({ fit = false } = {}) {
  if (markers.length < 2) return;
  hideRoute();
  const request = latestRequest;
  setStatus('Computing the route…');

  const [from, to] = markers.map((marker) => {
    const { lat, lng } = marker.getLatLng().wrap();
    return [lat, lng];
  });
  try {
    const route = await engine.route(from, to);
    if (request === latestRequest) showRoute(route, fit);
  } catch (error) {
    if (request === latestRequest) setStatus(`No route: ${error.message}.`, true);
  }
}

// The panel covers the right side of wide screens and the bottom of narrow ones.
function fitBesidePanel(area) {
  const panel = document.querySelector('.panel');
  const below = window.matchMedia('(max-width: 600px)').matches;
  map.fitBounds(area, {
    paddingTopLeft: [40, 40],
    paddingBottomRight: below ? [40, panel.offsetHeight + 40] : [panel.offsetWidth + 40, 40],
  });
}

function showRoute(route, fit) {
  const line = L.polyline(route.points, { color: '#1557c0', weight: 6, opacity: 0.85 });
  routeLayer.addLayer(line);
  // Dashed lines show the gap between the chosen points and the road network.
  [route.from, route.to].forEach((point, i) => {
    routeLayer.addLayer(L.polyline([markers[i].getLatLng(), point],
      { color: '#1c2733', weight: 3, dashArray: '2 7' }));
  });

  $('duration').textContent = formatDuration(route.duration_ms);
  $('length').textContent = formatLength(route.length_m);
  $('algorithms').replaceChildren(...route.algorithms.map((algorithm) => {
    const row = document.createElement('tr');
    const name = document.createElement('th');
    name.scope = 'row';
    name.textContent = algorithm.name;
    const time = document.createElement('td');
    time.textContent = formatTime(algorithm.time_us);
    const settled = document.createElement('td');
    settled.textContent = algorithm.settled.toLocaleString('en');
    row.append(name, time, settled);
    return row;
  }));
  $('result').hidden = false;

  const gap = Math.max(route.from_offset_m, route.to_offset_m);
  setStatus(gap > 500
    ? `The nearest junction is ${formatLength(gap)} from your point.`
    : 'Drag A or B to change the route.');
  if (fit) fitBesidePanel(line.getBounds());
}

map.on('click', (event) => {
  if (!bounds) return;
  if (markers.length === 2) clearAll();
  addMarker(event.latlng);
  $('clear').disabled = false;
  if (markers.length === 1) setStatus('Click again to choose a destination.');
  else updateRoute();
});

$('clear').addEventListener('click', clearAll);

$('random').addEventListener('click', () => {
  clearAll();
  const [[south, west], [north, east]] = bounds;
  for (let i = 0; i < 2; i += 1) {
    addMarker([south + Math.random() * (north - south), west + Math.random() * (east - west)]);
  }
  $('clear').disabled = false;
  updateRoute({ fit: true });
});

function showProgress(fraction) {
  $('progress').hidden = false;
  $('progress').value = fraction;
}

// Opening the public site with ?benchmark measures this device.
async function runBenchmark(loadMs) {
  const files = [performance.getEntriesByType('navigation')[0],
    ...performance.getEntriesByType('resource')]
    .filter((entry) => new URL(entry.name).origin === location.origin);
  const downloaded = files.reduce((sum, entry) => sum + entry.transferSize, 0);
  setStatus('Measuring, please wait…');
  await new Promise((resolve) => { setTimeout(resolve, 200); }); // show the message

  const result = await engine.benchmark(10000, 100, 42);
  const lines = [
    `Load time: ${(loadMs / 1000).toFixed(2)} s`,
    `Downloaded: ${(downloaded / 1e6).toFixed(2)} MB (0 if cached)`,
    ...result.algorithms.map((algorithm) =>
      `${algorithm.name}: ${algorithm.mean_us.toFixed(1)} µs mean, ${algorithm.routes} routes`),
    `Mismatches: ${result.mismatches}`,
    navigator.userAgent,
  ];
  $('report').textContent = lines.join('\n');
  $('report').hidden = false;
  setStatus('Benchmark finished.');
}

// `engine` comes from engine.js: the local server, or WebAssembly on the
// public site.
engine.load(showProgress).then(async (info) => {
  const loadMs = performance.now(); // since the visitor opened the page
  bounds = info.bounds;
  map.fitBounds(bounds);
  $('random').disabled = false;
  setStatus('Click the map to choose a start.');
  if (engine.benchmark && location.search === '?benchmark') await runBenchmark(loadMs);
}).catch((error) => setStatus(`Something went wrong: ${error.message}.`, true))
  .finally(() => { $('progress').hidden = true; });
