const test = require('node:test')
const assert = require('node:assert/strict')
const {parseSites,matches}=require('./extension/rules')
test('domain boundaries',()=>{
  const sites=parseSites('Example.com, example.com\nfoo.net')
  assert.deepEqual(sites,['example.com','foo.net'])
  for(const url of ['https://example.com','http://news.example.com./a'])assert(matches(url,sites))
  for(const url of ['https://notexample.com','https://example.com.evil.org','brave://example.com','https://safe.org/example.com'])assert(!matches(url,sites))
  assert.throws(()=>parseSites('https://foo.com/path'))
})
test('only unpinned matches close while focusing',async ()=>{
  const event=()=>({addListener(fn){this.fire=fn}})
  const port={onMessage:event(),onDisconnect:event()}
  const tabs=[{id:1,url:'https://example.com'},{id:2,url:'https://example.com',pinned:true},{id:3,url:'https://ok.org'}]
  const removed=[],data={sites:['example.com']}
  global.importScripts=()=>{global.matches=matches}
  global.chrome={runtime:{connectNative:()=>port,onStartup:event(),onInstalled:event()},
    storage:{session:{set(){}},local:{get:async()=>data,set:v=>Object.assign(data,v)},onChanged:event()},
    alarms:{onAlarm:event()},action:{setBadgeText(){}},
    tabs:{query:async()=>tabs,get:async id=>tabs[id-1],remove:id=>removed.push(id),onUpdated:event(),onActivated:event()}}
  require('./extension/worker')
  port.onMessage.fire({remaining:30000})
  await new Promise(setImmediate)
  assert.deepEqual(removed,[1]);assert.deepEqual(data.vault,[tabs[0].url])
  port.onMessage.fire({remaining:0})
  chrome.tabs.onActivated.fire({tabId:1})
  await new Promise(setImmediate)
  assert.deepEqual(removed,[1])
})
