const express=require('express');
const http=require('http');
const WebSocket=require('ws');
const dgram=require('dgram');
const os=require('os');
const path=require('path');
const app=express(),server=http.createServer(app);
const wss=new WebSocket.Server({server,maxPayload:1024*1024});
const udp=dgram.createSocket('udp4');
const PORT=Number(process.env.PORT||3000),UDP_PORT=4210,DISCOVERY_PORT=4211;
let espIP=null,espLastSeen=0,tickerActive=false;
app.use(express.static(path.join(__dirname,'public')));
app.get('/api/status',(_,res)=>res.json({udpPort:UDP_PORT,discoveryPort:DISCOVERY_PORT,espIP,espConnected:!!espIP&&(Date.now()-espLastSeen<10000),espLastSeen:espLastSeen||null,lanIPs:Object.values(os.networkInterfaces()).flat().filter(x=>x&&x.family==='IPv4'&&!x.internal).map(x=>x.address)}));
function broadcastStatus(){const payload=JSON.stringify({type:'status',espIP,espConnected:!!espIP&&(Date.now()-espLastSeen<10000)});for(const c of wss.clients)if(c.readyState===WebSocket.OPEN)c.send(payload);}
udp.on('message',(msg,rinfo)=>{const text=msg.toString();if(text==='HELLO54'){espIP=rinfo.address;espLastSeen=Date.now();udp.send(Buffer.from('ACK54'),rinfo.port,rinfo.address);broadcastStatus();}});
udp.on('error',e=>console.error('UDP discovery error:',e.message));
udp.bind(DISCOVERY_PORT,'0.0.0.0');
setInterval(()=>{if(espIP&&Date.now()-espLastSeen>10000){espIP=null;broadcastStatus();}},3000);
function sendEsp(payload){if(!espIP)return false;udp.send(payload,UDP_PORT,espIP);return true;}
function sendTicker(msg){
 const txt=String(msg.text||'').toUpperCase().replace(/[^A-Z0-9 .-]/g,'').slice(0,59).trim();if(!txt)return;
 const color=/^#[0-9a-f]{6}$/i.test(msg.color||'')?msg.color:'#00eaff';
 const map=Array.isArray(msg.map)&&msg.map.length===54?msg.map:Array.from({length:54},(_,i)=>i);
 const speed=Math.max(1,Math.min(10,Number(msg.speed)||5)),direction=(msg.direction==='right'?1:0)|(msg.orientation==='horizontal'?2:0);
 const b=Buffer.alloc(64+Buffer.byteLength(txt,'ascii'));b.write('TXT2',0,'ascii');b[4]=speed;b[5]=direction;
 b[6]=parseInt(color.slice(1,3),16);b[7]=parseInt(color.slice(3,5),16);b[8]=parseInt(color.slice(5,7),16);
 for(let i=0;i<54;i++){const v=Number(map[i]);b[9+i]=Number.isInteger(v)&&v>=0&&v<54?v:255;}
 b[63]=txt.length;b.write(txt,64,'ascii');sendEsp(b);tickerActive=true;
}
function stopTicker(){tickerActive=false;sendEsp(Buffer.from('TXT0'))}
wss.on('connection',ws=>ws.on('message',(data,isBinary)=>{
 if(isBinary){if(!tickerActive&&data.length===166&&data.toString('ascii',0,4)==='PX54')sendEsp(data);return;}
 try{const m=JSON.parse(data.toString());
  if(m.type==='setIP'&&/^(\d{1,3}\.){3}\d{1,3}$/.test(m.ip)){espIP=m.ip;espLastSeen=Date.now();broadcastStatus();}
  if(m.type==='brightness'){const p=Buffer.alloc(5);p.write('PXL!',0,'ascii');p[4]=Math.max(0,Math.min(255,Number(m.value)||0));sendEsp(p);}
  if(m.type==='tickerStart')sendTicker(m);
  if(m.type==='tickerStop'){stopTicker();sendEsp(Buffer.from('SAVE'));}
  if(m.type==='mediaPlay'&&tickerActive)stopTicker();
  if(m.type==='clear'){const p=Buffer.alloc(166);p.write('PX54',0,'ascii');sendEsp(p);}
  if(m.type==='saveLast')sendEsp(Buffer.from('SAVE'));
 }catch(e){console.error('WebSocket message:',e.message)}
}));
server.listen(PORT,'0.0.0.0',()=>{const ips=Object.values(os.networkInterfaces()).flat().filter(x=>x&&x.family==='IPv4'&&!x.internal).map(x=>`http://${x.address}:${PORT}`);console.log(`Pixel54 Studio: http://localhost:${PORT}`);console.log('LAN:',ips.join(' | '));});
