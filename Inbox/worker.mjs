// Write-only service. Enrollment and reading use the operator's database access.
const bit = [0, 1], axis = [-1, 1], cm = [-4000, 4000]
const ranges = [
  [cm, cm, axis, axis, [0, 2000], [-360, 360], [500, 10000], bit, [0, 100], bit,
    [0, 2], [-1, 2], [-1, 32], cm, cm, bit],
  [[0, 2], cm, cm, [0, 6]],
  [[0, 7], bit, bit, cm, cm, cm, cm, [0, 5], bit, [0, 2]],
  [[0, 5], bit, bit],
  [[0, 60000], [0, 60000], [0, 60000]],
]
const maxBytes = 24576
const int = (x, lo, hi) => Number.isInteger(x) && lo <= x && x <= hi
const object = (v, keys) => v && typeof v === 'object' &&
  !Array.isArray(v) && Object.keys(v).sort().join(' ') === keys
const hex = (x, n) => typeof x === 'string' && x.length === n && /^[0-9a-f]+$/.test(x)
const relative = x => int(x, 0, 21600000)

function header(h) {
  return object(h, 'build layout pace run v watch') && h.v === 1 && hex(h.run, 32) &&
    hex(h.build, 64) && hex(h.layout, 8) && int(h.pace, 0, 3) && int(h.watch, 0, 1)
}

function packet(p) {
  if (!object(p, 'done notes rows run seq v') || p.v !== 1 || !hex(p.run, 32) ||
      !int(p.seq, 0, 899) || !int(p.done, 0, 1) || !Array.isArray(p.rows) ||
      p.rows.length > 200 || !Array.isArray(p.notes) || p.notes.length > 6 ||
      !(p.done || p.rows.length || p.notes.length)) return false
  let last = -1
  for (const row of p.rows) {
    if (!Array.isArray(row) || !int(row[0], 0, ranges.length - 1) ||
        !relative(row[1]) || row[1] < last) return false
    const bounds = ranges[row[0]]
    if (row.length !== bounds.length + 2 ||
        !bounds.every(([lo, hi], i) => int(row[i + 2], lo, hi))) return false
    if (row[0] === 0 && (row[14] === 0 || (row[14] < 0 && (row[15] || row[16])))) return false
    last = row[1]
  }
  for (const note of p.notes) {
    if (!Array.isArray(note) || note.length !== 4) return false
    const [ms, question, choice, text] = note
    if (!relative(ms) || !int(question, 0, 6) || !int(choice, 0, 4) ||
        typeof text !== 'string' || text.length > 800 || /[\u0000-\u0008\u000b-\u001f\u007f]/u.test(text) ||
        /[\ud800-\udfff]/u.test(text) || (question ? !choice : (choice || !text.trim()))) return false
  }
  return true
}

async function parseBody(request) {
  const size = Number(request.headers.get('content-length'))
  if (!request.body || size > maxBytes) return null
  const reader = request.body.getReader()
  const buffer = new Uint8Array(maxBytes)
  let used = 0
  for (;;) {
    const {value, done} = await reader.read()
    if (done) break
    if (used + value.length > maxBytes) {
      await reader.cancel()
      return null
    }
    buffer.set(value, used)
    used += value.length
  }
  try {
    return JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(buffer.subarray(0, used)))
  } catch {
    return null
  }
}

async function tokenDigest(value) {
  const bytes = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(value))
  return Array.from(new Uint8Array(bytes), x => x.toString(16).padStart(2, '0')).join('')
}

async function open(db, digest, h) {
  const changes = await db.prepare(
    'UPDATE OR IGNORE permits SET run=?, pace=?, watch=?, opened=coalesce(opened, unixepoch()) ' +
    'WHERE digest=? AND build=? AND layout=? AND valid_until>unixepoch() ' +
    'AND (run IS NULL OR (run=? AND pace=? AND watch=?)) ' +
    'AND NOT EXISTS (SELECT 1 FROM packets WHERE run=? AND done=1)'
  ).bind(h.run, h.pace, h.watch, digest, h.build, h.layout, h.run, h.pace, h.watch, h.run).run()
  return changes.meta.changes === 1
}

async function append(db, digest, p) {
  const body = JSON.stringify({rows: p.rows, notes: p.notes, done: p.done})
  if (new TextEncoder().encode(body).length > maxBytes) return false
  const from = p.rows.length ? p.rows[0][1] : 21600000
  const until = p.rows.length ? p.rows[p.rows.length-1][1] : 0
  // The predecessor and insert share a statement. Retrying an identical packet never adds a vote.
  const result = await db.prepare(
    'INSERT INTO packets(run,seq,last_ms,done,body) ' +
    'SELECT p.run, ?, max(coalesce(prev.last_ms,0),?), ?, ? FROM permits p ' +
    'LEFT JOIN packets prev ON prev.run=p.run AND prev.seq=? ' +
    'WHERE p.digest=? AND p.run=? AND p.valid_until>unixepoch() ' +
    'AND (?=0 OR (prev.done=0 AND prev.last_ms<=?)) ' +
    'ON CONFLICT(run,seq) DO UPDATE SET body=excluded.body WHERE packets.body=excluded.body'
  ).bind(p.seq, until, p.done, body, p.seq-1, digest, p.run, p.seq, from).run()
  return result.meta.changes === 1
}

const reply = (status, body = '') => new Response(body, {
  status, headers: {'cache-control': 'no-store', 'content-type': 'text/plain; charset=utf-8'}
})

export default {
  async fetch(request, env) {
    try {
      const url = new URL(request.url)
      if (request.method !== 'POST' || url.search ||
          !['/v1/start','/v1/batch'].includes(url.pathname)) return reply(404)
      if (url.protocol !== 'https:' || request.headers.get('content-type')?.split(';')[0] !== 'application/json')
        return reply(415)
      const authorization = request.headers.get('authorization') || ''
      if (!authorization.startsWith('Bearer ') || !hex(authorization.slice(7), 64)) return reply(401)
      const digest = await tokenDigest(authorization.slice(7))
      const data = await parseBody(request)
      const admission = url.pathname.endsWith('/start')
      if (!(admission ? header(data) : packet(data))) return reply(400)
      const accepted = admission ? await open(env.STUDY, digest, data) : await append(env.STUDY, digest, data)
      if (!accepted) return reply(409)
      return reply(200, data.run + '/' + (admission ? 'start' : data.seq))
    } catch {
      return reply(503)
    }
  }
}
