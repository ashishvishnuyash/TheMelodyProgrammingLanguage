import {spawnSync} from 'node:child_process'
import assert from 'node:assert/strict'
const textDocument={uri:'file:///demo.mdy',text:'fn twice(x: int): int { return x * 2 }\nprint(twice(2))'}
const packets=[
  {id:1,method:'initialize'},
  {method:'textDocument/didOpen',params:{textDocument}},
  {id:2,method:'textDocument/hover',params:{textDocument,position:{line:1,character:7}}},
  {id:3,method:'textDocument/completion',params:{textDocument}},
  {id:4,method:'shutdown'}
]
const input=packets.map(p=>JSON.stringify({jsonrpc:'2.0',...p})).map(s=>'Content-Length: '+Buffer.byteLength(s)+'\r\n\r\n'+s).join('')
const result=spawnSync(process.execPath,['editor/vscode/server.js'],{input,encoding:'utf8'})
assert.equal(result.status,0,result.stderr)
const replies=result.stdout.split(/Content-Length: \d+\r\n\r\n/).slice(1).map(s=>JSON.parse(s))
assert.equal(replies[1].result.contents.value,'fn twice(x: int): int')
assert.equal(replies[2].result[0].label,'twice')
console.log('Language server passed')
