const PROBLEMS = {
  password: 'That didn’t connect. Check the password and try again.',
  not_found: 'The display can’t find that network. Check the name, and that it is 2.4 GHz.',
  timeout: 'That didn’t connect. Check the password and try again.',
  bad_ssid: 'Enter the network name.',
  bad_password: 'A Wi-Fi password has at least 8 characters.',
  unreachable: 'The display didn’t answer. Check that your phone is still on its network.',
};

let chosen = null;  // the picked network, or null when typing a hidden one's name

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
    button.append(name, signal(network.rssi));
    button.addEventListener('click', () => pick(network));
    item.append(button);
    return item;
  }));
  byId('searching').textContent = found.length
    ? 'Choose the network it should use.' : 'No networks found. Move the display closer to your router.';
  byId('again').disabled = false;
}

function pick(network) {
  chosen = network;
  byId('password').value = '';
  byId('ssid').value = network ? network.ssid : '';
  if (network && !network.secure) return connect();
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
  byId('connecting-title').textContent = 'Connecting to ' + ssid;
  show('connecting');
  try {
    await postJson('/api/wifi', { ssid, password: byId('password').value });
  } catch (error) {
    return enter(error instanceof TypeError ? 'unreachable' : error.message);
  }
  // A missing answer is not a failure: the phone may have dropped off the
  // setup network while the display changed channel. Keep asking.
  for (;;) {
    await wait(1500);
    const status = await getJson('/api/status').catch(() => null);
    if (!status) continue;
    if (status.wifi.state === 'connected') return connected(status);
    if (status.wifi.state === 'failed') return enter(status.wifi.error);
  }
}

function connected({ wifi, host }) {
  byId('connected-title').textContent = 'The display is on ' + wifi.ssid;
  byId('connected-note').textContent =
    `Put your phone back on ${wifi.ssid} too, then open the address shown on the display.`;
  byId('screen-address').textContent = wifi.ip;
  byId('address').textContent = wifi.ip;
  byId('host').textContent = host;
  byId('open').href = 'http://' + wifi.ip + '/';
  show('connected');
}

byId('again').addEventListener('click', search);
byId('other').addEventListener('click', () => pick(null));
byId('back').addEventListener('click', () => show('choose'));
byId('show').addEventListener('click', () => {
  const hidden = byId('password').type === 'password';
  byId('password').type = hidden ? 'text' : 'password';
  byId('show').textContent = hidden ? 'Hide' : 'Show';
});
byId('form').addEventListener('submit', (event) => {
  event.preventDefault();
  connect();
});

// One request at a time, because the device answers them in turn.
getJson('/api/status').then(lendClock).catch(() => {}).then(search);
