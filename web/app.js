'use strict';

const DATA_URL = 'aircraft.json';
const POLL_MS = 1000;
const STALE_MS = 5000;             // no new data for this long = source stopped
const START_VIEW = [59.91, 10.75]; // Oslo, until the first aircraft shows up

const PREDICT_MAX_S = 10;          // stop gliding when no position arrives for this long
const SETTLE_MS = 600;             // how fast a wrong prediction is corrected
const TRAIL_MAX = 600;             // trail pieces kept per aircraft

const map = L.map('map', { preferCanvas: true }).setView(START_VIEW, 9);
L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
  maxZoom: 18,
  attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a>',
}).addTo(map);

const statusEl = document.getElementById('status');
const rowsEl = document.getElementById('rows');
const emptyEl = document.getElementById('empty');
const detailsEl = document.getElementById('details');

const planes = new Map();          // hex -> see addPlane()
const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
let selected = null;
let lastNow = null;
let lastChange = Date.now();
let hasZoomed = false;
let clockOffset = Infinity;        // browser clock minus receiver clock, ms
let zooming = false;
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

// Altitude in feet -> [hue, saturation, lightness]. The steps are uneven, since
// most of the traffic near an airport is below 10 000 ft.
const ALT_COLORS = [
  [0, [22, 95, 60]], [5000, [48, 92, 58]], [10000, [135, 60, 55]],
  [20000, [185, 80, 52]], [40000, [215, 95, 70]],
];

function altColor(ft) {
  if (ft === undefined) return 'hsl(0 0% 72%)';
  const alt = Math.max(0, Math.min(ft, 40000));
  const i = Math.max(1, ALT_COLORS.findIndex(([top]) => alt <= top));
  const [a0, c0] = ALT_COLORS[i - 1];
  const [a1, c1] = ALT_COLORS[i];
  const [h, sat, light] = c0.map((v, k) => v + ((c1[k] - v) * (alt - a0)) / (a1 - a0));
  return `hsl(${h.toFixed(0)} ${sat.toFixed(0)}% ${light.toFixed(0)}%)`;
}

const legend = L.control({ position: 'bottomleft' });
legend.onAdd = () => {
  const el = L.DomUtil.create('div', 'legend');
  const bar = L.DomUtil.create('div', 'bar', el);
  bar.style.background = `linear-gradient(to right, ${ALT_COLORS.map(([ft]) => altColor(ft)).join(', ')})`;
  const scale = L.DomUtil.create('div', 'scale', el);
  for (const [ft] of ALT_COLORS) L.DomUtil.create('span', '', scale).textContent = ft / 1000;
  L.DomUtil.create('div', '', el).textContent = 'Høyde i 1000 fot';
  return el;
};
legend.addTo(map);

function addPlane(a, pos) {
  const marker = L.marker(pos, { riseOnHover: true }).on('click', () => select(a.hex)).addTo(map);
  const p = {
    marker,
    icon: '',                      // shape and size now in use
    trail: L.layerGroup().addTo(map),
    head: L.polyline([pos, pos], { weight: 2.5, interactive: false }).addTo(map),
    last: pos,                     // last received position
    time: 0,                       // browser time of `last`, ms
    north: 0, east: 0,             // speed in degrees per second
    offLat: 0, offLon: 0,          // shown minus predicted, fades to 0
    offTime: 0,
  };
  planes.set(a.hex, p);
  return p;
}

function removePlane(hex) {
  const p = planes.get(hex);
  p.marker.remove();
  p.trail.remove();
  p.head.remove();
  planes.delete(hex);
}

// Where the aircraft should be at time t, from its last position and speed.
function predict(p, t) {
  if (reducedMotion.matches) return p.last;
  const s = Math.max(0, Math.min((t - p.time) / 1000, PREDICT_MAX_S));
  return L.latLng(p.last.lat + p.north * s, p.last.lng + p.east * s);
}

// Predicted position plus what is left of the last correction.
function shownAt(p, t) {
  const at = predict(p, t);
  if (reducedMotion.matches) return at;
  const left = Math.exp(-(t - p.offTime) / SETTLE_MS);
  return L.latLng(at.lat + p.offLat * left, at.lng + p.offLon * left);
}

function place(p, t) {
  const at = shownAt(p, t);
  p.marker.setLatLng(at);
  p.head.setLatLngs([p.last, at]);
}

function updateIcon(p, a) {
  const { shape, size } = iconFor(a);
  if (p.icon !== shape + size) {
    p.icon = shape + size;
    p.marker.setIcon(L.divIcon({
      className: 'plane',
      iconSize: [size, size],
      html: `<svg viewBox="0 0 24 24"><path d="${SHAPES[shape]}"/></svg><span></span>`,
    }));
  }
  const el = p.marker.getElement();
  el.classList.toggle('selected', a.hex === selected);
  el.setAttribute('aria-label', name(a));
  el.style.color = altColor(a.alt_baro);
  // The shape points north, so the track can be used directly as rotation.
  el.firstElementChild.style.transform = `rotate(${Number(a.track) || 0}deg)`;
  el.lastElementChild.textContent = name(a);
}

function updatePlane(a) {
  const t = performance.now();
  const pos = L.latLng(a.lat, a.lon);
  const p = planes.get(a.hex) || addPlane(a, pos);
  const before = shownAt(p, t);
  const color = altColor(a.alt_baro);

  if (!p.last.equals(pos)) {
    p.trail.addLayer(L.polyline([p.last, pos], { color, weight: 2.5, interactive: false }));
    const pieces = p.trail.getLayers();
    if (pieces.length > TRAIL_MAX) p.trail.removeLayer(pieces[0]);
  }
  p.head.setStyle({ color });

  const age = a.seen_pos ?? a.seen;
  p.last = pos;
  p.time = (lastNow - age) * 1000 + clockOffset;
  const known = a.gs !== undefined && a.track !== undefined;
  const degrees = known ? a.gs / 3600 / 60 : 0;            // 1 NM = 1/60 degree
  const track = ((a.track || 0) * Math.PI) / 180;
  p.north = degrees * Math.cos(track);
  p.east = (degrees * Math.sin(track)) / Math.cos((a.lat * Math.PI) / 180);

  // Keep the aircraft where it was drawn and let the difference fade out.
  const target = predict(p, t);
  p.offLat = before.lat - target.lat;
  p.offLon = before.lng - target.lng;
  p.offTime = t;

  updateIcon(p, a);
  if (!zooming) place(p, t);
}

// Shows each callsign to the right or left of the aircraft, and hides it when
// neither side is free. The selected aircraft goes first.
function layoutLabels() {
  const overlaps = (r, q) => r.x < q.x + q.w && q.x < r.x + r.w && r.y < q.y + q.h && q.y < r.y + r.h;
  const items = [...planes].map(([hex, p]) => {
    const el = p.marker.getElement();
    const at = map.latLngToContainerPoint(p.marker.getLatLng());
    const half = el.offsetWidth / 2;
    return {
      hex, at, half, label: el.lastElementChild,
      box: { x: at.x - half * 0.8, y: at.y - half * 0.8, w: half * 1.6, h: half * 1.6 },
    };
  });
  items.sort((x, y) => (y.hex === selected) - (x.hex === selected) || x.hex.localeCompare(y.hex));

  const taken = [];
  for (const it of items) {
    const w = it.label.offsetWidth;
    const h = it.label.offsetHeight;
    const y = it.at.y - h / 2;
    const free = (x) => {
      const r = { x, y, w, h };
      return !taken.some((q) => overlaps(r, q))
        && !items.some((o) => o !== it && overlaps(r, o.box)) && r;
    };
    const right = free(it.at.x + it.half);
    const left = !right && free(it.at.x - it.half - w);
    const box = right || left;
    it.label.classList.toggle('left', Boolean(left));
    it.label.classList.toggle('crowded', !box && it.hex !== selected);
    if (box) taken.push(box);
  }
}

function drawMap() {
  const visible = current.filter((a) => a.lat !== undefined);
  const hexes = new Set(visible.map((a) => a.hex));
  for (const hex of [...planes.keys()]) {
    if (!hexes.has(hex)) removePlane(hex);
  }
  visible.forEach(updatePlane);

  if (!hasZoomed && visible.length > 0) {
    hasZoomed = true;
    map.setView([visible[0].lat, visible[0].lon], 10);
  }
  if (!zooming) layoutLabels();
}

// Leaflet animates the markers itself while zooming, so leave them alone then.
map.on('zoomstart', () => { zooming = true; });
map.on('zoomend', () => { zooming = false; layoutLabels(); });

function animate(t) {
  if (!zooming && !reducedMotion.matches) {
    for (const p of planes.values()) place(p, t);
  }
  requestAnimationFrame(animate);
}
requestAnimationFrame(animate);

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
    if (a.alt_baro !== undefined) tr.cells[1].style.color = altColor(a.alt_baro);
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
        clockOffset = Infinity;
      }
      lastNow = data.now;
      // The fastest delivery so far is the best estimate of the clock difference.
      clockOffset = Math.min(clockOffset, performance.now() - data.now * 1000);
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
