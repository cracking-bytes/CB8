importScripts('rules.js')
let until = 0
let connection
let queue = Promise.resolve()
function inspect(id) {
  if (Date.now() >= until) return
  queue = queue.then(async () => {
    const {sites = [], vault = []} = await chrome.storage.local.get(['sites','vault'])
    const tab = await chrome.tabs.get(id)
    if (tab.pinned || tab.incognito || !matches(tab.url, sites) || Date.now() >= until) return
    await chrome.storage.local.set({vault: [tab.url,...vault.filter(u=>u!==tab.url)].slice(0,50)})
    const current = await chrome.tabs.get(id)
    if (current.url === tab.url && !current.pinned && !current.pendingUrl && Date.now() < until)
      await chrome.tabs.remove(id)
  }).catch(() => {}) // Tab may already have closed.
}
async function scan() {
  if (Date.now() < until)
    for (const tab of await chrome.tabs.query({})) inspect(tab.id)
}
function status(remaining, linked) {
  until = remaining > 0 ? Date.now() + remaining : 0
  chrome.storage.session.set({until,linked})
  chrome.action.setBadgeText({text: until ? 'ON' : ''})
  scan()
}
function connect() {
  if (connection) return
  connection = chrome.runtime.connectNative('local.byte.focus')
  connection.onMessage.addListener(msg => status(msg.remaining, true))
  connection.onDisconnect.addListener(() => {
    void chrome.runtime.lastError
    connection = null
    status(0, false)
    chrome.alarms.create('retry',{delayInMinutes:1})
  })
}
chrome.alarms.onAlarm.addListener(connect)
chrome.runtime.onStartup.addListener(connect)
chrome.runtime.onInstalled.addListener(connect)
chrome.tabs.onUpdated.addListener((id,change) => {
  if (change.url || change.status === 'complete') inspect(id)
})
chrome.tabs.onActivated.addListener(({tabId})=>inspect(tabId))
chrome.storage.onChanged.addListener((changes, area)=>{
  if (area === 'local' && changes.sites) scan()
})
connect()
