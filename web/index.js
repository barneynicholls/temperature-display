let filled = false;

async function refresh() {
  try {
    const status = await getJson('/api/status');
    const { reading, settings, sd } = status;
    byId('name').textContent = settings.name;
    if (reading) {
      const shown = settings.unit === 'F' ? reading.temperature_c * 1.8 + 32 : reading.temperature_c;
      byId('temperature').textContent = `${shown.toFixed(1)} °${settings.unit}`;
      byId('humidity').textContent = `${Math.round(reading.humidity)}% humidity`;
    } else {
      byId('temperature').textContent = '--';
      byId('humidity').textContent = 'The sensor is not answering';
    }
    byId('state').textContent = sd.error ? 'Not logging: check the SD card' : 'Logging to the SD card';
    if (!filled) {
      byId('set-name').value = settings.name;
      byId('set-unit').value = settings.unit;
      byId('set-interval').value = settings.log_interval_s;
      filled = true;
    }
    await lendTime(status);
  } catch {
    byId('state').textContent = 'The device is not answering';
  }
}

async function drawHistory() {
  const { points } = await getJson('/api/history');
  if (points.length < 2) return;
  const [start, end] = [points[0][0], points[points.length - 1][0]];
  const temps = points.map((p) => p[1]);
  // At least two degrees tall, so small changes do not look dramatic.
  const middle = (Math.min(...temps) + Math.max(...temps)) / 2;
  const span = Math.max(2, Math.max(...temps) - Math.min(...temps)) * 1.1;
  byId('line').setAttribute('points', points
    .map(([t, c]) => `${((t - start) / (end - start)) * 100},${50 - ((c - middle) / span) * 100}`)
    .join(' '));
}

async function listLogs() {
  const { files } = await getJson('/api/logs');
  files.sort((a, b) => b.name.localeCompare(a.name));
  byId('logs').replaceChildren(...files.map(({ name }) => {
    const item = document.createElement('li');
    const link = document.createElement('a');
    link.href = '/api/logs/file?name=' + encodeURIComponent(name);
    link.textContent = name;
    item.append(link);
    return item;
  }));
}

byId('form').addEventListener('submit', async (event) => {
  event.preventDefault();
  try {
    await postJson('/api/settings', {
      name: byId('set-name').value,
      unit: byId('set-unit').value,
      log_interval_s: Number(byId('set-interval').value),
    });
    await refresh();
  } catch {
    byId('state').textContent = 'The settings were not saved';
  }
});

async function start() {
  // One at a time: the device answers a single request at once.
  await refresh();
  await listLogs().catch(() => {});
  await drawHistory().catch(() => {});
  setInterval(refresh, 10000);
  setInterval(() => drawHistory().catch(() => {}), 300000);
}
start();
