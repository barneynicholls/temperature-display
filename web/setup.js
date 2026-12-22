const PROBLEMS = {
  password: 'The network refused that password.',
  not_found: 'That network was not found.',
  timeout: 'The network did not answer. Check the password and try again.',
  bad_ssid: 'Enter a network name.',
  bad_password: 'A Wi-Fi password has at least 8 characters.',
};

const say = (text) => { byId('message').textContent = text; };

async function listNetworks() {
  for (let tries = 0; tries < 15; tries++) {
    const result = await getJson('/api/networks').catch(() => ({ scanning: true, networks: [] }));
    if (!result.scanning) {
      byId('networks').replaceChildren(...result.networks.map((n) => new Option(n.ssid)));
      say(result.networks.length + ' networks found');
      return;
    }
    await wait(1000);
  }
  say('No networks found. You can type the name.');
}

async function join(event) {
  event.preventDefault();
  const ssid = byId('ssid').value;
  byId('join').disabled = true;
  say('Joining ' + ssid);
  try {
    await postJson('/api/wifi', { ssid, password: byId('password').value });
    // The phone can lose the setup network for a moment while the device joins.
    for (let tries = 0; tries < 40; tries++) {
      await wait(1000);
      const { wifi, host } = await getJson('/api/status').catch(() => ({ wifi: {} }));
      if (wifi.state === 'connected') {
        say(`Joined. Go back to ${ssid} and open http://${wifi.ip} or http://${host}`);
        return;
      }
      if (wifi.state === 'failed') throw new Error(wifi.error);
    }
    throw new Error('timeout');
  } catch (error) {
    say(PROBLEMS[error.message] || 'That did not work. Try again.');
  } finally {
    byId('join').disabled = false;
  }
}

byId('form').addEventListener('submit', join);
getJson('/api/status').then(lendTime).catch(() => {});
listNetworks();
