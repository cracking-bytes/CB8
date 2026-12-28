const el = id => document.getElementById(id)
async function refresh() {
  const {linked,until} = await chrome.storage.session.get(['linked','until'])
  el('state').textContent = !linked ? 'Bridge disconnected' : until > Date.now()
    ? 'Focusing · ' + Math.ceil((until-Date.now())/60000) + ' min left' : 'Ready · Start focus from CB8'
  const {vault=[]} = await chrome.storage.local.get('vault')
  el('links').replaceChildren(...vault.map(url=>{
    const a = document.createElement('a')
    a.textContent = url
    if (matches(url,[new URL(url).hostname])) {a.href=url; a.target='_blank'}
    return a
  }))
}
chrome.storage.local.get('sites').then(({sites=[]})=>el('sites').value=sites.join('\n'))
el('save').onclick = async () => {
  try {
    await chrome.storage.local.set({sites:parseSites(el('sites').value)})
    el('result').textContent='Saved'
  } catch(e) {el('result').textContent=e.message}
}
el('clear').onclick=()=>chrome.storage.local.remove('vault')
chrome.storage.onChanged.addListener(refresh)
refresh()
setInterval(refresh,1000)
