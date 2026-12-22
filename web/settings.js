// The Settings list and its pages: name, Wi-Fi networks, readings and software updates.
const UPDATE_SITE = 'https://raw.githubusercontent.com/barneynicholls/temperature-display/main/flash/';
const MAX_NETWORKS = 8;
const CHECK_AGAIN_AFTER = 600000;  // ms

let inRange = new Map();  // saved networks that were found, and their signal
let asking = '';          // the network that "Forget" was pressed for
let latest = null;        // the published version, from update.json
let check = 'none';       // none, checking, current, available or failed
let checkedAt = 0;

function openSettings(page) {
  if (page === 'name') fillName();
  if (page === 'readings') fillReadings();
  if (page === 'wifi') {
    asking = '';
    showNetworks();
    findNetworks();
  }
  if (page === 'software') byId('start-problem').hidden = true;
  if (page === 'changes') showAllChanges();
  if ((!page || page === 'software') && Date.now() - checkedAt > CHECK_AGAIN_AFTER) checkForUpdate();
}

function showSettingsList() {
  const { settings, sd, wifi, version } = status;
  setText('name-now', settings.name);
  setText('wifi-now', wifi.ip ? wifi.ssid : 'Not connected');
  setText('readings-now', sd.error ? 'No SD card'
    : `${settings.unit === 'F' ? 'Fahrenheit' : 'Celsius'}, saved every ${every(settings.log_interval_s)}`);
  byId('readings-now').className = sd.error ? 'bad' : '';
  setText('software-now', {
    available: latest && `Version ${latest.version} is available`,
    current: `Version ${version}, up to date`,
    failed: `Version ${version}, couldn’t check for updates`,
  }[check] || `Version ${version}`);
  byId('software-now').className = check === 'available' ? 'news' : '';
}

/* Name and readings */

function fillName() {
  byId('set-name').value = status.settings.name;
  showAddress(byId('set-name'), byId('set-address').firstElementChild);
  byId('moved').hidden = true;
  resetForm(byId('name-form'));
}

function fillReadings() {
  const { unit, log_interval_s: interval } = status.settings;
  byId('set-unit').value = unit;
  const select = byId('set-every');
  if (![...select.options].some((o) => Number(o.value) === interval)) {
    select.append(new Option(every(interval), interval));
  }
  select.value = interval;
  resetForm(byId('readings-form'));
}

function resetForm(form) {
  form.querySelector('.button').textContent = 'Save';
  form.querySelector('.bad').hidden = true;
}

// Sends only the given settings. The device keeps the others.
async function save(form, settings) {
  const button = form.querySelector('.button');
  resetForm(form);
  button.disabled = true;
  let saved = true;
  try {
    await postJson('/api/settings', settings);
    button.textContent = 'Saved';
  } catch {
    saved = false;
    form.querySelector('.bad').hidden = false;
  }
  button.disabled = false;
  return saved;
}

async function saveName(event) {
  event.preventDefault();
  const name = byId('set-name').value;
  const host = hostName(name);
  byId('moved').hidden = true;
  if (!await save(byId('name-form'), { name })) return;
  if (host !== status.host) {
    const link = byId('moved').querySelector('a');
    link.textContent = link.href = 'http://' + host;
    byId('moved').hidden = false;
  }
  await loadStatus();
}

async function saveReadings(event) {
  event.preventDefault();
  const settings = { unit: byId('set-unit').value, log_interval_s: Number(byId('set-every').value) };
  if (!await save(byId('readings-form'), settings)) return;
  await loadStatus();
  await loadHistory().catch(() => {});
}

/* Saved networks */

function action(text, label, run) {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'link';
  button.textContent = text;
  button.setAttribute('aria-label', label);
  button.addEventListener('click', run);
  return button;
}

function showNetworks() {
  const { saved, ssid, ip } = status.wifi;
  const joined = ip ? ssid : '';
  const strength = (name) => (name === joined ? 1 : inRange.get(name) ?? -1000);
  const names = [...saved].sort((a, b) => strength(b) - strength(a));

  byId('saved').replaceChildren(...names.map((name) => {
    const item = document.createElement('li');
    const text = document.createElement('div');
    const title = document.createElement('b');
    const note = document.createElement('div');
    const actions = document.createElement('div');
    const confirming = asking === name;
    title.textContent = confirming ? `Forget ${name}?` : name;
    note.className = 'small muted';
    actions.className = 'actions';
    if (confirming) {
      note.textContent = name === joined ? 'The display will disconnect.' : 'You will need its password again.';
      actions.append(action('Keep', 'Keep ' + name, () => ask('')));
    } else if (name === joined) {
      note.textContent = `Connected, ${ip}`;
    } else {
      note.textContent = inRange.has(name) ? 'In range' : 'Not in range';
      if (inRange.has(name)) actions.append(action('Connect', 'Connect to ' + name, () => joinSaved(name)));
    }
    const forgetButton = action('Forget', 'Forget ' + name, () => (confirming ? forget(name) : ask(name)));
    forgetButton.classList.toggle('bad', confirming);
    actions.append(forgetButton);
    text.append(title, note);
    item.append(text, actions);
    return item;
  }));
  byId('add').hidden = saved.length >= MAX_NETWORKS;
  byId('full').hidden = saved.length < MAX_NETWORKS;
}

function ask(name) {
  const last = name || asking;
  asking = name;
  byId('forget-problem').hidden = true;
  showNetworks();
  // The buttons were made again, so put the focus back in the same row.
  const label = name ? 'Keep ' + last : 'Forget ' + last;
  [...byId('saved').querySelectorAll('button')].find((b) => b.getAttribute('aria-label') === label)?.focus();
}

function joinSaved(name) {
  sessionStorage.setItem('join', name);
  location.href = '/setup.html';
}

async function forget(name) {
  try {
    await postJson('/api/wifi/forget', { ssid: name });
    status.wifi.saved = status.wifi.saved.filter((other) => other !== name);
    if (status.wifi.ssid === name) status.wifi.ip = '';
    asking = '';
    showNetworks();
  } catch {
    byId('forget-problem').hidden = false;
  }
}

async function findNetworks() {
  for (let tries = 0; tries < 15; tries++) {
    const result = await getJson('/api/networks').catch(() => null);
    if (result && !result.scanning) {
      inRange = new Map(result.networks.filter((n) => n.saved).map((n) => [n.ssid, n.rssi]));
      return showNetworks();
    }
    await wait(1000);
  }
}

/* Updates */

// Makes versions such as 0.1.0-beta2 and 0.1.0 comparable. A test version comes
// before the finished one, and anything else, such as a build of your own, before both.
function versionKey(version) {
  const match = /^(\d+)\.(\d+)\.(\d+)(?:-([a-z]+)\.?(\d*))?$/.exec(version);
  if (!match) return [];
  const [, major, minor, patch, stage, number] = match;
  return [Number(major), Number(minor), Number(patch), stage || '~', Number(number || 0)];
}

function isNewer(version, than) {
  const [a, b] = [versionKey(version), versionKey(than)];
  if (!b.length) return a.length > 0;
  const i = a.findIndex((part, index) => part !== b[index]);
  return i >= 0 && a[i] > b[i];
}

async function checkForUpdate() {
  if (check === 'checking') return;
  check = 'checking';
  showSoftware();
  try {
    const response = await fetch(UPDATE_SITE + 'update.json', { cache: 'no-store' });
    if (!response.ok) throw new Error(response.status);
    latest = await response.json();
    check = latest.builds[status.build] && isNewer(latest.version, status.version) ? 'available' : 'current';
    checkedAt = Date.now();
  } catch {
    check = 'failed';
  }
  showSoftware();
}

function showSoftware() {
  const { version } = status;
  const kept = 'Your settings, saved networks and readings are kept.';
  const [title, text, button] = {
    checking: ['Checking for updates', `The display has version ${version}.`, ''],
    available: [`Version ${latest?.version} is available`, `You have version ${version}. ${kept}`, ''],
    current: ['Up to date', `The display has the newest version, ${version}.`, 'Check again'],
    failed: ['Couldn’t check for updates',
      `The display has version ${version}. Your phone needs internet access to look for a newer one.`, 'Try again'],
  }[check];
  setText('software-title', title);
  setText('software-text', text);
  byId('software-update').hidden = check !== 'available';
  byId('check-again').hidden = !button;
  setText('check-again', button);
  setText('changes-link', check === 'available' && latest.changes
    ? `What’s new in version ${latest.version}` : 'What’s new');
  showSettingsList();
}

function showUpdateView(view) {
  showHeader(false);
  for (const span of document.querySelectorAll('.new-version')) span.textContent = latest.version;
  show(view);
}

// Takes the code off the small screen if it was asked for and not used.
function cancelCode() {
  if (!byId('update-code').hidden) postJson('/api/update/cancel', {}).catch(() => {});
}

async function startUpdate() {
  byId('start-problem').hidden = true;
  try {
    await postJson('/api/update/start', {});
  } catch (error) {
    setText('start-problem', error.message === 'too_many_tries'
      ? 'There were too many wrong codes. Wait 5 minutes, then try again.'
      : 'The display didn’t answer. Try again.');
    byId('start-problem').hidden = false;
    return showUpdateView('settings-software');
  }
  byId('code').value = '';
  byId('code-problem').hidden = true;
  showUpdateView('update-code');
  byId('code').focus();
}

async function checkCode(event) {
  event.preventDefault();
  const code = byId('code').value;
  try {
    await postJson('/api/update/check', { code });
  } catch (error) {
    setText('code-problem', {
      wrong_code: 'That code is wrong. Check the display and try again.',
      expired: 'That code has expired. Cancel and start again to get a new one.',
    }[error.message] || 'The display didn’t answer. Try again.');
    byId('code-problem').hidden = false;
    return;
  }
  install(code);
}

function showProgress(step, percent) {
  setText('update-step', percent === undefined ? step : `${step}, ${percent}%`);
  byId('update-bar').firstElementChild.style.width = (percent ?? 100) + '%';
  byId('update-bar').setAttribute('aria-valuenow', percent ?? 100);
}

async function download({ path, size, md5 }) {
  // The checksum in the address keeps a cache from sending an older file.
  const response = await fetch(`${UPDATE_SITE}${path}?${md5}`);
  if (!response.ok) throw new Error('download');
  const parts = [];
  let received = 0;
  const reader = response.body.getReader();
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    parts.push(value);
    received += value.length;
    showProgress('Downloading', Math.min(100, Math.floor((received / size) * 100)));
  }
  if (received !== size) throw new Error('download');
  return new Blob(parts);
}

// fetch cannot report how much has been sent, so this uses the older way.
function send(file, code, { size, md5 }) {
  return new Promise((resolve, reject) => {
    const form = new FormData();
    form.append('firmware', file, 'firmware.bin');
    const request = new XMLHttpRequest();
    request.open('POST', '/api/update?' + new URLSearchParams({ code, size, md5, version: latest.version }));
    request.upload.onprogress = (event) => {
      showProgress('Installing', Math.floor((event.loaded / event.total) * 100));
    };
    request.onerror = () => reject(new Error('interrupted'));
    request.onload = () => {
      if (request.status === 200) return resolve();
      let error = 'interrupted';
      try { error = JSON.parse(request.responseText).error; } catch { /* keep the general one */ }
      reject(new Error(error));
    };
    request.send(form);
  });
}

async function waitForVersion(version) {
  const deadline = Date.now() + 120000;
  while (Date.now() < deadline) {
    await wait(3000);
    const now = await fetch('/api/status', { signal: AbortSignal.timeout(5000) })
      .then((r) => r.json()).catch(() => null);
    if (now && now.version === version) return;
  }
  throw new Error('no_restart');
}

async function install(code) {
  const build = latest.builds[status.build];
  updating = true;
  showUpdateView('updating');
  try {
    showProgress('Downloading', 0);
    const file = await download(build).catch(() => { throw new Error('download'); });
    showProgress('Installing', 0);
    await send(file, code, build);
    showProgress('Restarting');
    await waitForVersion(latest.version);
    // The new version's own page says what has changed.
    sessionStorage.setItem('updated-from', status.version);
    location.replace('/');
    return;
  } catch (error) {
    const kept = `The display is still running version ${status.version} and nothing was lost. `;
    setText('update-problem', {
      download: kept + 'Your phone couldn’t download the update. Check that it has internet access, then try again.',
      needs_power_cycle: kept + 'Unplug it, plug it back in, then try again. It needs this once after being set up over USB.',
      no_restart: 'The display has not come back yet. Look at its screen. If it stays blank, unplug it and plug it back in.',
    }[error.message] || kept + 'Check that it has a good Wi-Fi signal, then try again.');
    showUpdateView('update-failed');
  }
  updating = false;
}

/* What's new */

// The notes come with the firmware, so they work without internet access.
const installedChanges = () => getJson('/changes.json').catch(() => []);

function listChanges(changes) {
  const list = document.createElement('ul');
  list.className = 'changes';
  list.append(...changes.map((change) => {
    const item = document.createElement('li');
    item.textContent = change;
    return item;
  }));
  return list;
}

function versionHeading(version) {
  const heading = document.createElement('h2');
  heading.className = 'heading';
  heading.textContent = 'Version ' + version;
  return heading;
}

async function showAllChanges() {
  const installed = await installedChanges();
  const published = check === 'available' && latest.changes ? latest.changes : [];
  const coming = published.filter(({ version }) => isNewer(version, status.version));
  byId('all-changes').replaceChildren(...[...coming, ...installed].map(({ version, changes }) => {
    const section = document.createElement('section');
    const note = document.createElement('p');
    note.className = 'small muted';
    if (coming.some((entry) => entry.version === version)) note.textContent = 'Available to install';
    if (version === status.version) note.textContent = 'On this display now';
    section.append(versionHeading(version), note, listChanges(changes));
    return section;
  }));
  markSeen();
}

// Shown when an update that this page started has finished.
async function showUpdated() {
  const from = sessionStorage.getItem('updated-from');
  sessionStorage.removeItem('updated-from');
  const entries = (await installedChanges()).filter(({ version }) => isNewer(version, from));
  setText('updated-version', status.version);
  byId('new-heading').hidden = entries.length !== 1;
  byId('new-changes').replaceChildren(...entries.flatMap(({ version, changes }) => (
    entries.length > 1 ? [versionHeading(version), listChanges(changes)] : [listChanges(changes)])));
  updating = true;  // stay here until Done, whatever the address says
  showHeader(false);
  show('updated');
}

// For a phone that did not see the update finish. The device remembers whether the
// notes have been read, because each phone and each address has its own storage.
function showNotice() {
  byId('notice').hidden = status.seen_version === status.version;
  setText('notice-version', status.version);
}

function markSeen() {
  if (status.seen_version === status.version) return;
  status.seen_version = status.version;
  showNotice();
  postJson('/api/settings', { changes_seen: true }).catch(() => {});
}

function closeUpdated() {
  updating = false;
  markSeen();
  showPage();
}

byId('name-form').addEventListener('submit', saveName);
byId('readings-form').addEventListener('submit', saveReadings);
for (const form of [byId('name-form'), byId('readings-form')]) form.addEventListener('input', () => resetForm(form));
byId('set-name').addEventListener('input', () => showAddress(byId('set-name'), byId('set-address').firstElementChild));
byId('check-again').addEventListener('click', checkForUpdate);
byId('code-form').addEventListener('submit', checkCode);
for (const button of document.querySelectorAll('.start-update')) button.addEventListener('click', startUpdate);
for (const button of document.querySelectorAll('.leave')) button.addEventListener('click', showPage);
byId('changes-read').addEventListener('click', closeUpdated);
byId('dismiss').addEventListener('click', markSeen);
