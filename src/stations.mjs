// Utilities shared by the host adapters and the C++ state machine.
import fs from 'node:fs'
import {join,dirname,resolve} from 'node:path'
import {fileURLToPath} from 'node:url'
import {createHash,randomBytes} from 'node:crypto'
import {execFileSync} from 'node:child_process'
export const H=resolve(dirname(fileURLToPath(import.meta.url)),'..')
export const hash=v=>createHash("sha256").update(typeof v==='string'||Buffer.isBuffer(v)?v:JSON.stringify(v)).digest('hex')
export const file=p=>fs.readFileSync(p,'utf8')
export const read=p=>JSON.parse(file(p))
export function put(p,o){
 fs.mkdirSync(dirname(p),{mode:0o700,recursive:true})
 const t=p+'.writing-'+process.pid+'-'+randomBytes(4).toString('hex')
 fs.writeFileSync(t,JSON.stringify(o)+'\n',{mode:0o600,flag:'wx'})
 fs.renameSync(t,p)
}
export function lockstep(v){return JSON.parse(execFileSync(join(process.env.PROOFLOOP_BIN||join(H,'build/bin'),'controller'),['step'],{input:JSON.stringify(v),timeout:5000,stdio:['pipe','pipe','pipe']}))}
