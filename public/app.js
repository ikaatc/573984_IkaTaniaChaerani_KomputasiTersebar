const $ = id => document.getElementById(id);
const format = (v, unit) => v == null ? '—' : `${v.toFixed(1)}${unit}`;
const time = v => new Date(v).toLocaleTimeString('id-ID');
let chartData = [];
function drawChart(data) {
  const canvas = $('chart'), ctx = canvas.getContext('2d');
  const w = canvas.clientWidth, h = canvas.clientHeight, dpr = window.devicePixelRatio || 1;
  if (!w || !h) return;
  canvas.width = Math.round(w*dpr); canvas.height = Math.round(h*dpr); ctx.scale(dpr,dpr);
  const values = data.map(d => d.suhu).filter(Number.isFinite);
  ctx.font = '12px system-ui'; ctx.fillStyle = '#627482';
  if (!values.length) {ctx.fillText('Menunggu data suhu valid...', 12, 30); $('chartInfo').textContent = 'Belum ada sampel valid.'; return;}
  const min = Math.floor(Math.min(...values)-1), max = Math.ceil(Math.max(...values)+1);
  const left = 45, right = w-16, top = 14, bottom = h-32;
  const x = i => left + (right-left)*i/Math.max(1,data.length-1);
  const y = v => bottom - (v-min)/(max-min)*(bottom-top);
  for(let i=0;i<=4;i++){const v=min+(max-min)*i/4; const yy=y(v);ctx.strokeStyle='#dce5ea';ctx.beginPath();ctx.moveTo(left,yy);ctx.lineTo(right,yy);ctx.stroke();ctx.fillText(v.toFixed(1)+'°',2,yy+4);}
  ctx.strokeStyle='#147d79';ctx.lineWidth=2;ctx.beginPath();let connected=false;
  data.forEach((d,i)=>{if(!Number.isFinite(d.suhu)){connected=false;return;}if(connected)ctx.lineTo(x(i),y(d.suhu));else ctx.moveTo(x(i),y(d.suhu));connected=true;});ctx.stroke();
  ctx.fillStyle='#147d79';data.forEach((d,i)=>{if(Number.isFinite(d.suhu)){ctx.beginPath();ctx.arc(x(i),y(d.suhu),2.5,0,Math.PI*2);ctx.fill();}});
  ctx.fillStyle='#627482';ctx.fillText(time(data[0].waktu),left,bottom+20);if(data.length>1){ctx.textAlign='right';ctx.fillText(time(data.at(-1).waktu),right,bottom+20);}
  $('chartInfo').textContent=`Minimum ${Math.min(...values).toFixed(1)} °C · Maksimum ${Math.max(...values).toFixed(1)} °C (sampel valid)`;
}
async function refresh(){
  try{
    const [a,b]=await Promise.all([fetch('/api/sensor',{cache:'no-store'}),fetch('/api/history',{cache:'no-store'})]);
    if(!a.ok||!b.ok)throw Error('HTTP error');
    const {latest:d,rataRata,jumlahSampel,online}=await a.json();const history=await b.json();
    $('connection').textContent=online?'ESP32 online':d?'ESP32 offline / data lama':'Menunggu ESP32';$('connection').className='status '+(online?'online':d?'offline':'');
    $('updated').textContent=d?`Data terakhir: ${new Date(d.waktu).toLocaleString('id-ID')} · ID ${d.id}${d.sensorValid?'':' · DHT11 gagal dibaca'}`:'Belum ada data masuk.';
    $('suhu').textContent=format(d?.suhu,' °C');$('kelembapan').textContent=format(d?.kelembapan,' %');
    $('hujan').textContent=d?(d.hujan?'Hujan':'Tidak hujan'):'—';$('kipas').textContent=d?(d.kipas?'Menyala':'Mati'):'—';$('atap').textContent=d?(d.atap==='TERTUTUP'?'Tertutup':'Terbuka'):'—';$('servo').textContent=`Perintah sudut servo: ${d?d.servo+'°':'—'}`;
    $('rata').textContent=format(rataRata,' °C');$('samples').textContent=`${jumlahSampel} sampel valid`;$('count').textContent=`${history.length} data`;
    chartData=history;drawChart(chartData);
    $('history').replaceChildren(...history.slice(-10).reverse().map(d=>{const tr=document.createElement('tr');[time(d.waktu),d.id,format(d.suhu,' °C'),format(d.kelembapan,' %'),d.hujan?'Ya':'Tidak',d.kipas?'ON':'OFF',d.servo+'°'].forEach(v=>{const td=document.createElement('td');td.textContent=v;tr.append(td);});return tr;}));
  }catch(e){$('connection').textContent='Server tidak terjangkau';$('connection').className='status offline';$('updated').textContent='Data yang terlihat mungkin sudah tidak terbaru.';}
  finally{setTimeout(refresh,2000);}
}
window.addEventListener('resize',()=>drawChart(chartData));refresh();
