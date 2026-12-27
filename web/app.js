'use strict';

const DATA_URL = 'aircraft.json';
const POLL_MS = 1000;
const STALE_MS = 5000;             // no new data for this long = source stopped
const START_VIEW = [59.91, 10.75]; // Oslo, until the first aircraft shows up

const map = L.map('map').setView(START_VIEW, 9);
L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
  maxZoom: 18,
  attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a>',
}).addTo(map);

const statusEl = document.getElementById('status');
const rowsEl = document.getElementById('rows');
const emptyEl = document.getElementById('empty');

const planes = new Map();          // hex -> { marker, trail }
let selected = null;
let lastNow = null;
let lastChange = Date.now();
let hasZoomed = false;
let current = [];

const name = (a) => a.flight || a.hex.toUpperCase();
const num = (v) => (v === undefined ? '–' : Math.round(v).toLocaleString('no'));

function vertical(a) {
  if (a.baro_rate === undefined || Math.abs(a.baro_rate) < 200) return '';
  return a.baro_rate > 0 ? ' ↑' : ' ↓';
}

function planeIcon(a) {
  // The shape points north, so the track can be used directly as rotation.
  return L.divIcon({
    className: a.hex === selected ? 'plane selected' : 'plane',
    iconSize: [32, 32],
    html: `<svg viewBox="0 0 24 24" style="transform:rotate(${Number(a.track) || 0}deg)">
      <path d="M12 1.5c.9 0 1.5 1.2 1.5 2.8v4.4l8 4.8v2l-8-2.4v4.6l2.5 1.9v1.6L12 20.1l-4 1.1v-1.6l2.5-1.9v-4.6l-8 2.4v-2l8-4.8V4.3c0-1.6.6-2.8 1.5-2.8z"/></svg>`,
  });
}

function removePlane(hex) {
  const p = planes.get(hex);
  p.marker.remove();
  p.trail.remove();
  planes.delete(hex);
}

function drawMap() {
  const visible = current.filter((a) => a.lat !== undefined);
  const hexes = new Set(visible.map((a) => a.hex));
  for (const hex of [...planes.keys()]) {
    if (!hexes.has(hex)) removePlane(hex);
  }

  for (const a of visible) {
    const pos = L.latLng(a.lat, a.lon);
    let p = planes.get(a.hex);
    if (!p) {
      p = {
        marker: L.marker(pos).on('click', () => select(a.hex)).addTo(map),
        trail: L.polyline([pos], { color: '#14599c', weight: 2, opacity: 0.7 }).addTo(map),
      };
      p.marker.bindTooltip('', { permanent: true, direction: 'right', offset: [16, 0] });
      planes.set(a.hex, p);
    }
    const points = p.trail.getLatLngs();
    if (!points[points.length - 1].equals(pos)) p.trail.addLatLng(pos);
    p.marker.setLatLng(pos).setIcon(planeIcon(a));
    const label = document.createElement('span');
    label.textContent = name(a);
    p.marker.setTooltipContent(label);
  }

  if (!hasZoomed && visible.length > 0) {
    hasZoomed = true;
    map.setView([visible[0].lat, visible[0].lon], 10);
  }
}

function drawList() {
  const sorted = [...current].sort((x, y) => x.hex.localeCompare(y.hex));
  const rows = sorted.map((a) => {
    const tr = document.createElement('tr');
    tr.classList.toggle('selected', a.hex === selected);

    const button = document.createElement('button');
    button.type = 'button';
    button.dataset.hex = a.hex;
    button.textContent = name(a);
    if (a.flight) {
      const hex = document.createElement('small');
      hex.textContent = a.hex.toUpperCase();
      button.append(hex);
    }
    tr.insertCell().append(button);

    for (const text of [num(a.alt_baro) + vertical(a), num(a.gs), num(a.track), num(a.seen)]) {
      tr.insertCell().textContent = text;
    }
    return tr;
  });

  // The rows are rebuilt every second, so keep the keyboard focus.
  const focused = document.activeElement?.dataset?.hex;
  rowsEl.replaceChildren(...rows);
  if (focused) rowsEl.querySelector(`[data-hex="${CSS.escape(focused)}"]`)?.focus();
  emptyEl.hidden = rows.length > 0;
}

function draw() {
  drawMap();
  drawList();
}

function select(hex) {
  selected = selected === hex ? null : hex;
  const p = planes.get(selected);
  if (p) map.panTo(p.marker.getLatLng());
  draw();
}

// The rows are rebuilt every second, so listen on tbody instead of each row.
rowsEl.addEventListener('click', (e) => {
  const button = e.target.closest('button');
  if (button) select(button.dataset.hex);
});

function setStatus(text, isError) {
  statusEl.classList.toggle('error', isError);
  if (statusEl.textContent !== text) statusEl.textContent = text;
}

async function poll() {
  try {
    const res = await fetch(DATA_URL, { cache: 'no-store' });
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    const data = await res.json();

    if (data.now !== lastNow) {
      if (lastNow !== null && data.now < lastNow) {
        [...planes.keys()].forEach(removePlane);   // the capture was restarted
      }
      lastNow = data.now;
      lastChange = Date.now();
      current = data.aircraft;
      draw();
    }
    if (Date.now() - lastChange > STALE_MS) {
      setStatus('Ingen nye data. Viser siste kjente posisjoner.', true);
    } else {
      setStatus(`${current.length} fly`, false);
    }
  } catch (err) {
    setStatus(`Får ikke lest ${DATA_URL}. Kjører iq2adsb?`, true);
  }
  setTimeout(poll, POLL_MS);
}

poll();
