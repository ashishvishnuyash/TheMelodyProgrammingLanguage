// LSP over stdio. No external dependencies or workspace code execution.
const { declarations } = require('./extension')
const documents = new Map()
let buffer = Buffer.alloc(0)
let stopped = false
function send(packet) {
  const body = Buffer.from(JSON.stringify({jsonrpc:'2.0',...packet}))
  process.stdout.write('Content-Length: '+body.length+'\r\n\r\n')
  process.stdout.write(body)
}
function range(s) {
  return {start:{line:s.line,character:s.column},end:{line:s.line,character:s.column+s.name.length}}
}
function answer({method,params:p}) {
  if (method==='initialize') return {capabilities:{
    textDocumentSync:1,hoverProvider:true,definitionProvider:true,
    documentSymbolProvider:true,completionProvider:{triggerCharacters:['.']}
  }}
  if (method==='shutdown') { stopped=true; return null }
  if (method==='exit') process.exit(stopped ? 0 : 1)
  const doc = p?.textDocument
  if (!doc) return
  if (method==='textDocument/didOpen') { documents.set(doc.uri, doc.text); return }
  if (method==='textDocument/didClose') { documents.delete(doc.uri); return }
  if (method==='textDocument/didChange') { documents.set(doc.uri,p.contentChanges.at(-1).text); return }
  const source = documents.get(doc.uri) || ''
  const symbols = declarations(source)
  if (method==='textDocument/documentSymbol') return symbols.map(s=>({
    name:s.name,detail:s.signature,kind:({fn:12,let:13,class:5})[s.kind],range:range(s),selectionRange:range(s)
  }))
  if (method==='textDocument/completion') return symbols.map(s=>({
    label:s.name,detail:s.signature,kind:s.kind==='fn'?3:6
  }))
  const pos=p.position
  if (!pos) return null
  const line=source.split(/\r?\n/)[pos.line] || ''
  const token=[...line.matchAll(/\b\w+\b/g)].find(t=>t.index<=pos.character && t.index+t[0].length>=pos.character)
  const candidates=symbols.filter(s=>s.name===token?.[0])
  const s=candidates.filter(s=>s.line<=pos.line).pop() || candidates[0]
  if (!s) return null
  if (method==='textDocument/definition') return {uri:doc.uri,range:range(s)}
  if (method==='textDocument/hover') return {contents:{language:'melody',value:s.signature}}
}
process.stdin.on('data',part=>{
  buffer=Buffer.concat([buffer,part])
  while (buffer.length) {
    const split=buffer.indexOf('\r\n\r\n')
    if (split<0) return
    const length=Number(/Content-Length:\s*(\d+)/i.exec(buffer.subarray(0,split).toString())?.[1])
    if (!Number.isSafeInteger(length) || length>16777216) process.exit(1)
    const end=split+4+length
    if (buffer.length<end) return
    const bytes=buffer.subarray(split+4,end)
    buffer=buffer.subarray(end)
    let packet
    try {
      packet=JSON.parse(bytes)
      const result=answer(packet)
      if (packet.id!==undefined) send({id:packet.id,result:result??null})
    } catch(e) { send({id:packet?.id??null,error:{code:-32603,message:e.message}}) }
  }
})
