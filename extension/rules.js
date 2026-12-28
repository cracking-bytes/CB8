function matches(url, sites) {
  try {
    const {protocol, hostname} = new URL(url)
    if (!['http:', 'https:'].includes(protocol)) return false
    const host = hostname.replace(/\.$/, '')
    return sites.some(site => host === site || host.endsWith('.' + site))
  } catch { return false }
}

function parseSites(text) {
  return [...new Set(text.toLowerCase().split(/[\s,]+/).filter(Boolean).map(site => {
    if (!/^[a-z0-9-]+(\.[a-z0-9-]+)+$/.test(site))
      throw Error('Use domains only, like reddit.com')
    return site
  }))]
}
if (typeof module !== 'undefined') module.exports = {matches, parseSites}
