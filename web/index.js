const DAY = 86400;
const WIDTH = 350;   // chart units, as in the SVG viewBox
const HEIGHT = 120;
const MISSING = 900;  // seconds without a point before the line breaks
const FILES_SHOWN = 14;

let status = null;
let points = [];  // {time, temp, humid}, in the chosen unit
let end = 0;      // the time at the right edge of the charts
let files = [];

const degrees = (celsius) => Math.round(status.settings.unit === 'F' ? celsius * 1.8 + 32 : celsius);
const clock = (seconds) => new Date(seconds * 1000).toLocaleTimeString('en-GB', { hour: '2-digit', minute: '2-digit' });
const setText = (id, text) => { byId(id).textContent = text; };
const ago = (seconds) => clock(Date.now() / 1000 - seconds);

function every(seconds) {
  if (seconds === 3600) return 'hour';
  if (seconds === 60) return 'minute';
  return seconds % 60 ? `${seconds} seconds` : `${seconds / 60} minutes`;
}

function showStatus() {
  const { reading, settings, sd, wifi } = status;
  setText('name', settings.name);
  document.title = settings.name;
  const shown = reading ? degrees(reading.temperature_c) + '°' : '--';
  setText('temperature', shown);
  byId('temperature').classList.toggle('wide', shown.length > 3);
  setText('humidity', reading ? Math.round(reading.humidity) + '%' : '--');

  let note;
  if (!reading) {
    const last = status.last_reading_age_s;
    note = 'The sensor is not responding. ' + (last === undefined ? '' : `Last reading at ${ago(last)}. `)
      + 'Check its wiring, then restart the device.';
  } else if (sd.error) {
    note = 'No SD card. Readings are not being saved. Insert a card to start logging again.';
    if (sd.error === 'write_failed') note = 'The SD card could not be written. Readings are not being saved. Check the card.';
  } else {
    note = `Updated at ${ago(reading.age_s)}. Saving to the SD card every ${every(settings.log_interval_s)}.`;
  }
  setText('note', note);
  byId('note').className = 'small ' + (reading && !sd.error ? 'muted' : 'bad');

  setText('wifi', wifi.ip ? `${wifi.ssid}, ${wifi.ip}` : 'Not connected');
  setText('card', sd.error ? 'Not saving. Check the card' : 'Saving readings');
  setText('zone', settings.tz_name.split('/').pop().replace(/_/g, ' ') + ', set from your phone');
}

function fillSettings() {
  const { name, unit, log_interval_s: interval } = status.settings;
  byId('set-name').value = name;
  byId('set-unit').value = unit;
  const select = byId('set-every');
  if (![...select.options].some((o) => Number(o.value) === interval)) {
    select.append(new Option(every(interval), interval));
  }
  select.value = interval;
}

// An axis from round numbers with some room above and below the data.
function axis(values, step, room) {
  return [Math.floor((Math.min(...values) - room) / step) * step,
    Math.ceil((Math.max(...values) + room) / step) * step];
}

const xAt = (time) => Math.max(0, ((time - end + DAY) / DAY) * WIDTH);

function steps(key, [low, high]) {
  let path = '';
  points.forEach((point, i) => {
    const x = xAt(point.time).toFixed(1);
    const y = (HEIGHT - ((point[key] - low) / (high - low)) * HEIGHT).toFixed(1);
    const joined = i > 0 && point.time - points[i - 1].time <= MISSING;
    path += joined ? `H${x}V${y}` : `M${x} ${y}h1`;
  });
  return path;
}

function showHistory() {
  byId('charts').hidden = points.length === 0;
  byId('no-history').hidden = points.length > 0;
  if (points.length === 0) return;

  const range = (key, unit) => {
    const values = points.map((p) => p[key]);
    return `Low ${Math.min(...values)}${unit}, high ${Math.max(...values)}${unit}`;
  };
  setText('day-range', range('temp', '°'));
  setText('temp-range', range('temp', '°'));
  setText('humid-range', range('humid', '%'));

  for (const [key, step, room, unit] of [['temp', 4, 1, '°'], ['humid', 10, 5, '%']]) {
    const [low, high] = axis(points.map((p) => p[key]), step, room);
    const line = steps(key, high - low < 8 ? [low - 4, high] : [low, high]);
    for (const path of document.querySelectorAll('path.' + key)) path.setAttribute('d', line);
    const [top, bottom] = byId(key + '-scale').children;
    top.textContent = high + unit;
    bottom.textContent = (high - low < 8 ? low - 4 : low) + unit;
  }

  for (const times of document.querySelectorAll('.times')) {
    times.replaceChildren(...[24, 18, 12, 6, 0].map((hours) => {
      const label = document.createElement('span');
      label.textContent = hours ? clock(end - hours * 3600) : 'Now';
      return label;
    }));
  }

  const slider = byId('when');
  const atLatest = !slider.max || slider.value === slider.max;
  slider.max = points.length - 1;
  if (atLatest) slider.value = slider.max;
  showPoint();
}

function showPoint() {
  const index = Number(byId('when').value);
  const point = points[index];
  const label = index === points.length - 1 ? 'Latest' : clock(point.time);
  setText('temp-at', point.temp + '°');
  setText('humid-at', point.humid + '%');
  setText('when-text', label);
  byId('when').setAttribute('aria-valuetext', `${label}, ${point.temp}°, ${point.humid}%`);
  for (const marker of document.querySelectorAll('.marker')) {
    marker.setAttribute('x1', xAt(point.time));
    marker.setAttribute('x2', xAt(point.time));
  }
}

function scrub(event) {
  const box = event.currentTarget.getBoundingClientRect();
  const time = end - DAY + ((event.clientX - box.left) / box.width) * DAY;
  let nearest = 0;
  points.forEach((point, i) => {
    if (Math.abs(point.time - time) < Math.abs(points[nearest].time - time)) nearest = i;
  });
  byId('when').value = nearest;
  showPoint();
}

// Files are named by UTC day, such as 20261222.csv.
function fileLabel(name) {
  const match = /^(\d{4})(\d\d)(\d\d)\.csv$/.exec(name);
  if (!match) return 'Before the time was set';
  const [, year, month, day] = match;
  if (`${year}-${month}-${day}` === new Date().toISOString().slice(0, 10)) return 'Today';
  const date = new Date(Date.UTC(year, month - 1, day));
  const options = { weekday: 'short', day: 'numeric', month: 'long', timeZone: 'UTC' };
  if (Number(year) !== new Date().getUTCFullYear()) options.year = 'numeric';
  return date.toLocaleDateString('en-GB', options).replace(',', '');
}

function showFiles(count) {
  byId('no-files').hidden = files.length > 0;
  byId('older').hidden = files.length <= count;
  byId('files').replaceChildren(...files.slice(0, count).map(({ name }) => {
    const item = document.createElement('li');
    const link = document.createElement('a');
    const label = document.createElement('span');
    const action = document.createElement('b');
    label.textContent = fileLabel(name);
    action.textContent = 'Download CSV';
    link.href = '/api/logs/file?name=' + encodeURIComponent(name);
    link.setAttribute('aria-label', 'Download ' + label.textContent);
    link.append(label, action);
    item.append(link);
    return item;
  }));
}

function showTab() {
  const tab = ['history', 'settings'].find((id) => location.hash === '#' + id) || 'now';
  for (const main of document.querySelectorAll('main')) main.hidden = main.id !== tab;
  for (const link of document.querySelectorAll('nav a')) {
    if (link.hash === '#' + tab) link.setAttribute('aria-current', 'page');
    else link.removeAttribute('aria-current');
  }
  scrollTo(0, 0);
}

async function loadStatus() {
  try {
    status = await getJson('/api/status');
    await lendClock(status);
    showStatus();
  } catch {
    setText('note', 'The display is not answering. Trying again.');
    byId('note').className = 'small bad';
  }
}

async function loadHistory() {
  const history = await getJson('/api/history');
  end = history.now;
  points = history.points
    .filter(([time]) => time >= end - DAY)
    .map(([time, celsius, humidity]) => ({ time, temp: degrees(celsius), humid: Math.round(humidity) }));
  showHistory();
}

async function loadFiles() {
  files = (await getJson('/api/logs')).files;
  // Dated files first, newest at the top.
  const key = ({ name }) => (/^\d/.test(name) ? name : '0');
  files.sort((a, b) => key(b).localeCompare(key(a)));
  showFiles(FILES_SHOWN);
}

async function save(event) {
  event.preventDefault();
  const button = byId('save');
  button.disabled = true;
  byId('save-problem').hidden = true;
  try {
    await postJson('/api/settings', {
      name: byId('set-name').value,
      unit: byId('set-unit').value,
      log_interval_s: Number(byId('set-every').value),
    });
    button.textContent = 'Saved';
    await loadStatus();
    await loadHistory();
  } catch (error) {
    setText('save-problem', error.message === 'bad_name'
      ? 'Use only plain letters, numbers and symbols in the name.' : 'That was not saved. Try again.');
    byId('save-problem').hidden = false;
  }
  button.disabled = false;
}

addEventListener('hashchange', showTab);
byId('form').addEventListener('submit', save);
byId('form').addEventListener('input', () => setText('save', 'Save'));
byId('when').addEventListener('input', showPoint);
byId('older').addEventListener('click', () => showFiles(files.length));
for (const chart of document.querySelectorAll('.scrub')) {
  chart.addEventListener('pointerdown', scrub);
  chart.addEventListener('pointermove', scrub);
}

async function start() {
  showTab();
  // One request at a time, because the device answers them in turn.
  while (!status) {
    await loadStatus();
    if (!status) await wait(3000);
  }
  fillSettings();
  await loadHistory().catch(() => {});
  await loadFiles().catch(() => {});
  setInterval(loadStatus, 10000);
  setInterval(() => loadHistory().catch(() => {}), 300000);
}
start();
