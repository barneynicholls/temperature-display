const PROBLEMS = {
  password: 'That didn’t connect. Check the password and try again.',
  not_found: 'The display can’t find that network. Check the name, and that it is 2.4 GHz.',
  timeout: 'That didn’t connect. Check the password and try again.',
  bad_ssid: 'Enter the network name.',
  bad_password: 'A Wi-Fi password has at least 8 characters.',
  unreachable: 'The display didn’t answer. Check that your phone is still on its network.',
};

let chosen = null;  // the picked network, or null when typing a hidden one's name
let failed = '';    // a network that could not be joined

function show(view) {
  for (const main of document.querySelectorAll('main')) main.hidden = main.id !== view;
  scrollTo(0, 0);
}

function signal(rssi) {
  const level = rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : 1;
  const ns = 'http://www.w3.org/2000/svg';
  const svg = document.createElementNS(ns, 'svg');
  svg.setAttribute('viewBox', '0 0 22 18');
  svg.setAttribute('role', 'img');
  svg.setAttribute('aria-label', `Signal ${level} of 4`);
  for (let i = 0; i < 4; i++) {
    const bar = document.createElementNS(ns, 'rect');
    const height = 5 + i * 4;
    const box = { x: i * 6, y: 18 - height, width: 4, height, rx: 1 };
    for (const [name, value] of Object.entries(box)) bar.setAttribute(name, value);
    if (i < level) bar.setAttribute('class', 'on');
    svg.append(bar);
  }
  return svg;
}

async function search() {
  show('choose');
  byId('wifi-failed').hidden = !failed;
  byId('wifi-failed').textContent = `Couldn’t connect to ${failed}. Its password may have changed.`;
  byId('again').disabled = true;
  byId('searching').textContent = 'Searching for networks';
  byId('networks').replaceChildren();
  let found = [];
  for (let tries = 0; tries < 15; tries++) {
    const result = await getJson('/api/networks').catch(() => ({ scanning: true }));
    if (!result.scanning) {
      found = result.networks;
      break;
    }
    await wait(1000);
  }
  found.sort((a, b) => b.rssi - a.rssi);
  byId('networks').replaceChildren(...found.map((network) => {
    const item = document.createElement('li');
    const button = document.createElement('button');
    const name = document.createElement('span');
    name.textContent = network.ssid;
    button.type = 'button';
    button.append(name);
    if (network.saved) {
      const label = document.createElement('small');
      label.textContent = network.ssid === failed ? 'Enter password' : 'Saved';
      if (network.ssid === failed) label.className = 'bad';
      button.append(label);
    }
    button.append(signal(network.rssi));
    button.addEventListener('click', () => pick(network));
    item.append(button);
    return item;
  }));
  const saved = found.some((network) => network.saved);
  byId('choose-title').textContent = saved ? 'Choose a network' : 'Connect the display to your Wi-Fi';
  byId('searching').textContent = saved ? 'Saved networks connect without asking for the password.'
    : found.length ? 'Choose the network it should use.' : 'No networks found. Move the display closer to your router.';
  byId('again').disabled = false;
}

function pick(network) {
  chosen = network;
  byId('password').value = '';
  byId('ssid').value = network ? network.ssid : '';
  if (network && network.saved && network.ssid === failed && network.secure) return enter('password');
  if (network && (network.saved || !network.secure)) return connect();
  enter();
}

function enter(problem) {
  byId('enter-title').textContent = chosen
    ? (chosen.secure ? 'Enter the password for ' : 'Connect to ') + chosen.ssid : 'Connect to a hidden network';
  byId('ssid-field').hidden = Boolean(chosen);
  byId('password-field').hidden = Boolean(chosen) && !chosen.secure;
  byId('problem').hidden = !problem;
  byId('problem').textContent = problem ? PROBLEMS[problem] || PROBLEMS.timeout : '';
  byId('form').classList.toggle('failed', Boolean(problem));
  byId('connect').textContent = problem ? 'Try again' : 'Connect';
  show('enter');
  if (chosen && !problem) byId('password').focus();
}

async function connect() {
  const ssid = byId('ssid').value;
  const password = byId('password').value;
  const request = { ssid };
  // A saved network needs its password only when that has changed.
  if (password || !chosen || !chosen.saved) request.password = password;
  if (!chosen) request.hidden = true;
  byId('connecting-title').textContent = 'Connecting to ' + ssid;
  show('connecting');
  try {
    await postJson('/api/wifi', request);
  } catch (error) {
    return enter(error instanceof TypeError ? 'unreachable' : error.message);
  }
  // A missing answer is not a failure: the phone may have dropped off the
  // setup network while the display changed channel. Keep asking.
  for (;;) {
    await wait(1500);
    const status = await getJson('/api/status').catch(() => null);
    if (!status) continue;
    // After a failure the display goes back to a network it knows, so check the name.
    const { wifi } = status;
    if (wifi.failed && wifi.failed.ssid === ssid) {
      failed = ssid;
      return enter(wifi.failed.error);
    }
    if (wifi.state === 'connected' && wifi.ssid === ssid) return connected(status);
  }
}

function connected({ wifi, host }) {
  byId('connected-title').textContent = 'The display is on ' + wifi.ssid;
  byId('connected-note').textContent =
    `Put your phone on ${wifi.ssid} too, then open its address. If the display has a button, press it to see a code to scan.`;
  byId('host').textContent = 'http://' + host;
  byId('address').textContent = 'http://' + wifi.ip;
  byId('open').href = 'http://' + wifi.ip + (location.pathname === '/' ? '/' : '/#settings/wifi');
  show('connected');
}

byId('again').addEventListener('click', search);
byId('other').addEventListener('click', () => pick(null));
byId('back').addEventListener('click', search);
byId('show').addEventListener('click', () => {
  const hidden = byId('password').type === 'password';
  byId('password').type = hidden ? 'text' : 'password';
  byId('show').textContent = hidden ? 'Hide' : 'Show';
});
byId('form').addEventListener('submit', (event) => {
  event.preventDefault();
  connect();
});

byId('name').addEventListener('input', () => showAddress(byId('name'), byId('name-address').firstElementChild));
byId('name-form').addEventListener('submit', async (event) => {
  event.preventDefault();
  byId('name-problem').hidden = true;
  try {
    await postJson('/api/settings', { name: byId('name').value });
    search();
  } catch {
    byId('name-problem').hidden = false;
  }
});

async function start() {
  // The display opens this page as "/" on its own network, and Settings links to it by name.
  byId('settings').hidden = location.pathname === '/';
  const status = await getJson('/api/status').catch(() => null);
  if (!status) return search();
  await lendClock(status).catch(() => {});
  if (status.wifi.failed) failed = status.wifi.failed.ssid;

  const join = sessionStorage.getItem('join');  // picked in Settings
  sessionStorage.removeItem('join');
  if (join) return pick({ ssid: join, secure: true, saved: true });
  if (status.wifi.saved.length) return search();
  byId('name').value = status.settings.name;
  showAddress(byId('name'), byId('name-address').firstElementChild);
  show('naming');
}
start();
