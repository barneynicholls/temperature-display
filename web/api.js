// Shared by both pages: calls to the device, and its time and time zone.
const byId = (id) => document.getElementById(id);
const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

async function getJson(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(response.status);
  return response.json();
}

async function postJson(path, data) {
  const response = await fetch(path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(data),
  });
  const body = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(body.error || response.status);
  return body;
}

// The device's address for a name, by the same rule as core::hostName.
function hostName(name) {
  return (name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-/, '').slice(0, 24).replace(/-$/, '')
    || 'temperature') + '.local';
}

// Shows the address under a name field as it is typed.
function showAddress(input, output) {
  output.textContent = 'http://' + hostName(input.value);
}

// The device's clock library takes a rule such as "GMT0BST,M3.5.0/1,M10.5.0"
// and not a name such as "Europe/London", so work the rule out from this
// browser's own clock changes this year.
function timeZoneRule(year = new Date().getFullYear()) {
  const offset = (ms) => -new Date(ms).getTimezoneOffset();
  const changes = [];
  const end = new Date(year + 1, 0, 1).getTime();
  const day = 86400000;
  for (let t = new Date(year, 0, 1).getTime(); t < end; t += day) {
    if (offset(t) === offset(t + day)) continue;
    let [low, high] = [t, t + day];
    while (high - low > 60000) {
      const middle = Math.floor((low + high) / 120000) * 60000;
      if (offset(middle) === offset(low)) low = middle; else high = middle;
    }
    changes.push({ before: offset(low), after: offset(high), at: high });
  }

  // The rule counts hours west of UTC, so the sign is the other way round.
  const hours = (minutes) => {
    const m = Math.abs(minutes);
    return (minutes < 0 ? '-' : '') + Math.floor(m / 60) + (m % 60 ? ':' + String(m % 60).padStart(2, '0') : '');
  };
  // Some places change their clocks in ways the rule cannot say. Use today's offset there.
  if (changes.length !== 2) return 'LST' + hours(-offset(Date.now()));

  const describe = ({ before, at }) => {
    const local = new Date(at + before * 60000);  // read through the UTC getters
    const date = local.getUTCDate();
    const lastWeek = date + 7 > new Date(Date.UTC(year, local.getUTCMonth() + 1, 0)).getUTCDate();
    return `M${local.getUTCMonth() + 1}.${lastWeek ? 5 : Math.ceil(date / 7)}.${local.getUTCDay()}/${
      hours(local.getUTCHours() * 60 + local.getUTCMinutes())}`;
  };
  const start = changes.find((c) => c.after > c.before);
  const stop = changes.find((c) => c.after < c.before);
  return `LST${hours(-start.before)}LDT${hours(-start.after)},${describe(start)},${describe(stop)}`;
}

// The device has no clock of its own. Lend it this one until it is online, and
// tell it the time zone the first time a browser opens it.
async function lendClock(status) {
  if (!status.time.synced) await postJson('/api/time', { epoch: Math.floor(Date.now() / 1000) });
  if (!status.settings.tz_name) {
    const name = Intl.DateTimeFormat().resolvedOptions().timeZone || 'Local time';
    await postJson('/api/settings', { tz: timeZoneRule(), tz_name: name });
    status.settings.tz_name = name;
  }
}
