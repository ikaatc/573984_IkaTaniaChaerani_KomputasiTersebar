const express = require('express');
const path = require('node:path');
const app = express();
const PORT = process.env.PORT || 3000;
const history = [];
const LIMIT = 100;
app.use(express.json({ limit: '8kb' }));
app.use('/api', (req, res, next) => { res.set('Cache-Control', 'no-store'); next(); });
app.use(express.static(path.join(__dirname, 'public')));

app.post('/api/sensor', (req, res) => {
  const d = req.body;
  const valid = d && Number.isInteger(d.id) && d.id >= 0 &&
    typeof d.sensorValid === 'boolean' && typeof d.hujan === 'boolean' &&
    typeof d.kipas === 'boolean' && [0, 90].includes(d.servo) &&
    (d.sensorValid ? Number.isFinite(d.suhu) && Number.isFinite(d.kelembapan) &&
      d.kelembapan >= 0 && d.kelembapan <= 100 : d.suhu === null && d.kelembapan === null);
  if (!valid) return res.status(400).json({ message: 'Data tidak valid' });
  const item = { id: d.id, suhu: d.suhu, kelembapan: d.kelembapan,
    sensorValid: d.sensorValid, hujan: d.hujan, kipas: d.kipas, servo: d.servo,
    atap: d.servo === 0 ? 'TERBUKA' : 'TERTUTUP', waktu: new Date().toISOString() };
  history.push(item);
  if (history.length > LIMIT) history.shift();
  console.log(`[${item.waktu}] ID ${item.id} | suhu ${item.suhu} | hujan ${item.hujan} | kipas ${item.kipas} | servo ${item.servo}`);
  res.status(201).json({ message: 'Data diterima', id: item.id });
});

app.get('/api/sensor', (req, res) => {
  const latest = history.at(-1) || null;
  const samples = history.filter(d => d.sensorValid);
  const rataRata = samples.length ? samples.reduce((total, d) => total + d.suhu, 0) / samples.length : null;
  res.json({ latest, rataRata, jumlahSampel: samples.length,
    online: latest !== null && Date.now() - Date.parse(latest.waktu) < 10000 });
});
app.get('/api/history', (req, res) => res.json(history));
app.use((err, req, res, next) => {
  res.status(err.status === 413 ? 413 : err.status === 400 ? 400 : 500).json({ message: 'Permintaan gagal' });
});
if (require.main === module) app.listen(PORT, '0.0.0.0', () => console.log(`Dashboard: http://localhost:${PORT}`));
module.exports = app;
