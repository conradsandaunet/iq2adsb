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
const detailsEl = document.getElementById('details');

const planes = new Map();          // hex -> { marker, trail }
let selected = null;
let lastNow = null;
let lastChange = Date.now();
let hasZoomed = false;
let current = [];
const database = new Map();         // first 3 hex digits -> rows, null while loading

const name = (a) => a.flight || a.hex.toUpperCase();
const num = (v) => (v === undefined ? '–' : Math.round(v).toLocaleString('no'));

// Registration, type and model from web/db (made by tools/update_db.py).
// Returns {} until the file is loaded, or if the aircraft is not in it.
function lookup(hex) {
  const prefix = hex.slice(0, 3);
  if (!database.has(prefix)) {
    database.set(prefix, null);
    fetch(`db/${prefix}.json`)
      .then((res) => (res.ok ? res.json() : {}))
      .catch(() => ({}))
      .then((rows) => { database.set(prefix, rows); draw(); });
  }
  const row = database.get(prefix)?.[hex.slice(3)];
  return row ? { reg: row[0], type: row[1], model: row[2] } : {};
}

// Airline flights have three letters followed by a digit, e.g. SAS4112.
function airline(a) {
  return /^[A-Z]{3}\d/.test(a.flight || '') ? AIRLINES[a.flight.slice(0, 3)] : undefined;
}

// Emitter category sent by the aircraft itself.
const CATEGORIES = {
  A1: 'Lett fly', A2: 'Lite fly', A3: 'Stort fly', A4: 'Stort fly, kraftig turbulens',
  A5: 'Tungt fly', A6: 'Høy ytelse', A7: 'Helikopter',
  B1: 'Seilfly', B2: 'Ballong eller luftskip', B3: 'Fallskjermhopper',
  B4: 'Ultralett fly', B6: 'Drone', B7: 'Romfartøy',
};

const SHAPES = {
  jet: 'M12 1.5c.9 0 1.5 1.2 1.5 2.8v4.4l8 4.8v2l-8-2.4v4.6l2.5 1.9v1.6L12 20.1l-4 1.1v-1.6l2.5-1.9v-4.6l-8 2.4v-2l8-4.8V4.3c0-1.6.6-2.8 1.5-2.8z',
  light: 'M12 3c.9 0 1.4.9 1.4 2.2V8H22v3l-8.6.8-.5 5.7 3.1 1.2v1.8H8v-1.8l3.1-1.2-.5-5.7L2 11V8h8.6V5.2C10.6 3.9 11.1 3 12 3z',
  helicopter: 'M4.2 3.3 5.3 2.2 19.8 16.7 18.7 17.8zM19.8 3.3 18.7 2.2 4.2 16.7 5.3 17.8zM12 4.5c1.8 0 3 2 3 5s-1 5-2 5.6V20h2v1.8H9V20h2v-4.9c-1-.6-2-2.6-2-5.6s1.2-5 3-5z',
};

function iconFor(a) {
  if (a.category === 'A7') return { shape: 'helicopter', size: 30 };
  if (a.category === 'A1' || a.category === 'B4') return { shape: 'light', size: 26 };
  if (a.category === 'A5') return { shape: 'jet', size: 42 };
  return { shape: 'jet', size: 32 };
}

function vertical(a) {
  if (a.baro_rate === undefined || Math.abs(a.baro_rate) < 200) return '';
  return a.baro_rate > 0 ? ' ↑' : ' ↓';
}

function planeIcon(a) {
  // The shape points north, so the track can be used directly as rotation.
  const { shape, size } = iconFor(a);
  return L.divIcon({
    className: a.hex === selected ? 'plane selected' : 'plane',
    iconSize: [size, size],
    html: `<svg viewBox="0 0 24 24" style="transform:rotate(${Number(a.track) || 0}deg)">
      <path d="${SHAPES[shape]}"/></svg>`,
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
    const info = lookup(a.hex);
    const sub = document.createElement('small');
    sub.textContent = [info.type, info.reg].filter(Boolean).join(' · ')
      || (a.flight ? a.hex.toUpperCase() : '');
    if (sub.textContent) button.append(sub);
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

function drawDetails() {
  const a = current.find((x) => x.hex === selected);
  detailsEl.hidden = !a;
  if (!a) return;

  const info = lookup(a.hex);
  const title = document.createElement('h2');
  title.textContent = name(a);
  const company = document.createElement('p');
  company.textContent = airline(a) || '';

  const list = document.createElement('dl');
  const rate = a.baro_rate === undefined ? undefined
    : `${a.baro_rate > 0 ? '+' : ''}${num(a.baro_rate)} ft/min`;
  for (const [label, value] of [
    ['Modell', info.model || info.type],
    ['Registrering', info.reg],
    ['Klasse', CATEGORIES[a.category]],
    ['ICAO-kode', a.hex.toUpperCase()],
    ['Stigning', rate],
    ['Meldinger', num(a.messages)],
  ]) {
    if (!value) continue;
    const dt = document.createElement('dt');
    dt.textContent = label;
    const dd = document.createElement('dd');
    dd.textContent = value;
    list.append(dt, dd);
  }
  detailsEl.replaceChildren(title, company, list);
}

function draw() {
  drawMap();
  drawDetails();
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
