import assert from 'node:assert/strict'
import {createHash, randomBytes} from 'node:crypto'
import {readFileSync} from 'node:fs'
import {DatabaseSync} from 'node:sqlite'
import test from 'node:test'
import worker from './worker.mjs'

const random = size => randomBytes(size).toString('hex')
const schema = readFileSync(new URL('./schema.sql', import.meta.url), 'utf8')
const step = [0,1100,1027,-92,1,0,0,0,2500,0,100,0,0,-1,12,1062,-92,1]

function sample() {
  const database = new DatabaseSync(':memory:')
  database.exec(schema)
  const STUDY = {prepare: query => ({bind: (...params) => ({
    run: () => ({meta:database.prepare(query).run(...params)})
  })})}
  const key = random(32)
  const start = {v:1, run:random(16), build:random(32), layout:'6311db73', pace:2, watch:1}
  const batch = {v:1, run:start.run, seq:0, rows:[step], done:0, notes:[[1100,1,2,'Narrow here.']]}
  database.prepare("INSERT INTO permits(digest,cohort,build,layout,valid_until) VALUES (?,'guest',?,?,unixepoch()+3600)")
    .run(createHash('sha256').update(key).digest('hex'),start.build,start.layout)
  const send = (payload, token = key, route = payload.rows ? '/batch':'/start') =>
    worker.fetch(new Request('https://test.invalid/v1'+route, {
      method:'POST', body:JSON.stringify(payload),
      headers:{authorization:'Bearer '+token, 'content-type':'application/json'}
    }),{STUDY})
  const read = () => database.prepare('SELECT * FROM playtest_reports ORDER BY seq').all()
  return {start,batch,send,read,database}
}

test('A valid invitation admits one game. Only the operator can review the combined record.', async () => {
  const {start,batch,send,read} = sample()
  assert.equal((await send(batch)).status,409)
  assert.equal((await send(start, random(32))).status,409)
  assert.equal((await send({...start, build: random(32)})).status,409)
  assert.equal((await send({...start, cohort: 'script'})).status,400)
  assert.equal(await (await send(start)).text(),start.run+'/start')
  assert.equal((await send(start)).status,200)
  assert.equal((await send({...start, pace:3})).status,409)
  assert.equal((await send({...start, run:random(16)})).status,409)
  assert.equal((await send(batch, random(32))).status,409)
  assert.equal((await send(batch, undefined,'/read')).status,404)
  assert.equal(read().length,0)
  assert.equal(await (await send(batch)).text(),start.run+'/0')
  const rows = read()
  assert.equal(rows.length,1)
  assert.equal(rows[0].cohort,'guest')
  assert.equal(rows[0].last_ms,1100)
  assert.equal(rows[0].digest,undefined)
  assert.deepEqual(JSON.parse(rows[0].body), {rows:[step], notes:[[1100,1,2,'Narrow here.']], done:0})
})

test('Dropped acknowledgments, reordering and a closed run cannot duplicate a response', async () => {
  const {start,batch,send,read} = sample()
  await send(start)
  const last = {...batch, seq:1, done:1, rows:[], notes:[[1100,0,0,'I turned around.']]}
  assert.equal((await send(last)).status,409)
  const simultaneous = await Promise.all([send(batch), send(batch)])
  assert.deepEqual(simultaneous.map(r=>r.status), [200,200])
  assert.equal((await send({...batch, notes:[]})).status,409)
  assert.equal((await send({...last, rows:[[3,900,5,0,0]]})).status,409)
  assert.equal((await send(last)).status,200)
  assert.equal((await send(last)).status,200)
  assert.equal((await send(start)).status,409)
  assert.equal((await send({...batch, seq:2})).status,409)
  assert.equal(read().length,2)
  assert.equal(read()[1].done,1)
  assert.equal(read()[1].last_ms,1100)
})

test('Only bounded gameplay rows and explicit comments are stored', async () => {
  const {start,batch,send,read,database} = sample()
  await send(start)
  for (const bad of [
    {rows:[step.slice(1)]}, {rows:[[3,1,6,0,0]]}, {rows:[[5,1]]}, {rows:[step,[1,90,0,0,0,0]]},
    {rows:[[0,...step.slice(1,14),-1,1,0,0]]}, {rows:[step.map((v,i)=>i===6 ? 'unknown' : v)]},
    {rows:[step.map((v,i)=>i===1 ? 1.5 : v)]}, {rows:Array(201).fill(step)}, {rows:[], notes:[]},
    {notes:[[1,0,1,'']]}, {notes:[[1,0,0,' ']]}, {notes:[[1,0,0,'x'.repeat(801)]]},
    {notes:[[1,1,5,'yes']]}, {notes:[[1,1,1,'\u0000']]}, {notes:[[1,9,1,'hi']]},
    {notes:[[1,1,1,'hi','extra']]}, {log:'misc'}, {extra:'x'.repeat(25000)}, {seq:900},
  ]) assert.equal((await send({...batch, ...bad})).status,400)
  assert.equal(read().length,0)
  database.exec('UPDATE permits SET valid_until=unixepoch()-1')
  assert.equal((await send(start)).status,409)
  assert.equal((await send(batch)).status,409)
})

test('Raw events and free text remain readable in order', async () => {
  const {start,batch,send,read} = sample()
  await send(start)
  const rows=[step,[1,1200,0,100,10,0],[2,1300,5,1,0,5,7,10,15,2,1,1],[3,1400,4,0,1],[4,1450,60,28,0]]
  const notes=[[1100,0,0,'Tank < path\nRío 😐'],[1450,2,4,'']]
  assert.equal((await send({...batch,rows,notes})).status,200)
  assert.deepEqual(JSON.parse(read()[0].body),{rows,notes,done:0})
  assert.equal(read()[0].last_ms,1450)
})
