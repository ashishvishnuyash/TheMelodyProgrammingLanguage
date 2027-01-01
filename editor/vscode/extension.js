// Local, non-executing source hints. Each symbol retains its declaration range.
function declarations(source) {
  const symbols = []
  const pattern = /^[ \t]*(fn|let|class)[ \t]+([A-Za-z_]\w*)[ \t]*((?:<\w+>)?\([^)\n]*\))?[ \t]*(:[ \t]*\w+)?[ \t]*(?:=[ \t]*(.*))?$/gm
  const outline = source.replace(/\/\*[^]*?\*\//g, s => s.replace(/[^\n]/g, ' '))
    .replace(/^([ \t]*(?:fn|class)\s+[^{\n]+)\{.*$/gm,'$1')
  const lines = outline.split(/\r?\n/)
  for (const [line, text] of lines.entries()) {
    pattern.lastIndex = 0
    const match = pattern.exec(text)
    if (!match) continue
    const [, kind, name, args = '', annotation, value = ''] = match
    const column = text.indexOf(name, text.indexOf(kind) + kind.length)
    const literal = [[/^"/,'string'],[/^-?\d+\.\d+$/,'float'],[/^-?\d+$/,'int'],
      [/^(true|false)$/,'bool'],[/^\[/,'list'],[/^\{/,'dict']].find(([re]) => re.test(value.trim()))
    const type = annotation || (literal ? ': '+literal[1] : '')
    symbols.push({name, kind, line, column, signature:kind+' '+name+args+type})
  }
  return symbols
}
function activate(context) {
  const vs = require('vscode')
  const kinds = {fn:vs.SymbolKind.Function, let:vs.SymbolKind.Variable, class:vs.SymbolKind.Class}
  const range = s => new vs.Range(s.line,s.column,s.line,s.column+s.name.length)
  function lookup(doc,pos) {
    const word = doc.getWordRangeAtPosition(pos)
    if (!word) return
    const name = doc.getText(word)
    const matches = declarations(doc.getText()).filter(s => s.name === name)
    return matches.filter(s => s.line <= pos.line).pop() || matches[0]
  }
  const diagnostics = vs.languages.createDiagnosticCollection('melody')
  const revisions = new Map()
  function check(doc) {
    if (!vs.workspace.isTrusted || doc.languageId!=='melody' || doc.uri.scheme!=='file') return
    const key=doc.uri.toString()
    const version=doc.version
    revisions.set(key,version)
    const file=vs.workspace.getConfiguration('melody',doc.uri).get('compiler')
    if (!file || !require('path').isAbsolute(file)) return
    require('child_process').execFile(file,['check',doc.fileName],{timeout:7000,windowsHide:true},(err,out,stderr)=>{
      if (doc.isClosed || doc.version!==version || revisions.get(key)!==version) return
      const errors=[]
      for (const line of stderr.split(/\r?\n/)) {
        const found=/^.*:(\d+):(\d+): (.+)$/.exec(line)
        if (!found) continue
        const y=Number(found[1])-1, x=Number(found[2])-1
        if (y>=0 && y<doc.lineCount && x>=0)
          errors.push(new vs.Diagnostic(new vs.Range(y,x,y,x+1),found[3],vs.DiagnosticSeverity.Error))
      }
      diagnostics.set(doc.uri,errors)
    })
  }
  context.subscriptions.push(
    diagnostics,vs.workspace.onDidSaveTextDocument(check),
    vs.workspace.onDidCloseTextDocument(doc=>{diagnostics.delete(doc.uri);revisions.delete(doc.uri.toString())}),
    vs.languages.registerCompletionItemProvider('melody',{
      provideCompletionItems(doc) {
        return declarations(doc.getText()).map(s=>{
          const item = new vs.CompletionItem(s.name,s.kind==='fn'?vs.CompletionItemKind.Function:vs.CompletionItemKind.Variable)
          item.detail=s.signature
          return item
        })
      }
    }),
    vs.languages.registerDocumentSymbolProvider('melody',{
      provideDocumentSymbols(doc) {
        return declarations(doc.getText()).map(s => new vs.DocumentSymbol(s.name,s.signature,kinds[s.kind],doc.lineAt(s.line).range,range(s)))
      }
    }),
    vs.languages.registerHoverProvider('melody',{
      provideHover(doc,pos) {
        const s = lookup(doc,pos)
        if (s) return new vs.Hover({language:'melody',value:s.signature})
      }
    }),
    vs.languages.registerDefinitionProvider('melody',{
      provideDefinition(doc,pos) {
        const s = lookup(doc,pos)
        if (s) return new vs.Location(doc.uri,range(s))
      }
    })
  )
}
module.exports = {activate,declarations}
