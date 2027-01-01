import http from 'node:http'
import {createHash} from 'node:crypto'
import {once} from 'node:events'
import {spawn} from 'node:child_process'
const server = http.createServer()
server.on('upgrade',(req,socket)=>{
  const accept = createHash('sha1').update(req.headers['sec-websocket-key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64')
  socket.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: '+accept+'\r\n\r\n')
  let data=Buffer.alloc(0)
  socket.on('error',()=>socket.destroy())
  socket.on('data',chunk=>{
    data=Buffer.concat([data,chunk])
    if(data.length<12) return
    if(data[0]!==129 || data[1]!==134) return socket.destroy()
    const plain=Buffer.from(data.subarray(6,12))
    for(let i=0;i<plain.length;i++) plain[i]^=data[2+i%4]
    socket.end(Buffer.concat([Buffer.from([129,6]),plain]))
    data=Buffer.alloc(0)
  })
})
server.listen(0,'127.0.0.1')
await once(server,'listening')
const child=spawn(process.platform==='win32'?'build/melody.exe':'build/melody',
  ['tests/fixtures/socket.mdy','--port',String(server.address().port)],{stdio:'inherit',timeout:10000})
process.exitCode=(await once(child,'exit'))[0]??1
server.close()
