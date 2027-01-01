// Local test peers only. All client requests and checks run in Melody.
import http from 'node:http'
import https from 'node:https'
import { execFileSync, spawn } from 'node:child_process'
import { once } from 'node:events'
import { existsSync, mkdtempSync, readFileSync, rmSync, rmdirSync } from 'node:fs'

const temp = mkdtempSync('build/http-')
const gitSSL = 'C:/Program Files/Git/usr/bin/openssl.exe'
const waiting = []
const server = http.createServer((req,res) => {
  if (req.url === '/concurrent') {
    waiting.push(res)
    if (waiting.length === 8) waiting.forEach(r => r.end('ok'))
  } else if (req.url === '/echo') req.pipe(res)
  else if (req.url === '/slow') setTimeout(() => res.end('slow'), 400)
  else if (req.url === '/disconnect') req.socket.destroy()
  else if (req.url === '/api/generate') {
    req.resume()
    res.write(JSON.stringify({response:'{"answer":',done:false}) + '\n')
    setTimeout(() => res.end(JSON.stringify({response:'"hello"}',done:true}) + '\n'), 50)
  } else res.writeHead(404).end()
})
let tls
try {
  execFileSync(existsSync(gitSSL) ? gitSSL : 'openssl',
    ['req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=localhost',
     '-addext','subjectAltName=IP:127.0.0.1','-keyout',temp+'/key','-out',temp+'/crt'],{stdio:'pipe'})
  tls = https.createServer({key:readFileSync(temp+'/key'),cert:readFileSync(temp+'/crt')},
    (_,res) => res.end('untrusted'))
  for (const s of [server,tls]) {
    s.listen(0,'127.0.0.1')
    await once(s,'listening')
  }
  const exe = process.argv[2] || (process.platform === 'win32' ? 'build/melody.exe' : 'build/melody')
  const child = spawn(exe, ['tests/fixtures/http.mdy','--port',String(server.address().port),
    '--tls',String(tls.address().port)], {stdio:'inherit',timeout:15000})
  const [status] = await once(child,'exit')
  process.exitCode = status ?? 1
} finally {
  server.close()
  tls?.close()
  for (const file of ['key','crt']) rmSync(temp+'/'+file,{force:true})
  rmdirSync(temp)
}
