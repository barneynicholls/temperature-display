// Shared by both pages: the calls to the device.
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

// The device has no clock of its own, so lend it this one until it is online.
async function lendTime(status) {
  if (!status.time.synced) await postJson('/api/time', { epoch: Math.floor(Date.now() / 1000) });
}

const byId = (id) => document.getElementById(id);
const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
