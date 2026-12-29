import {execFileSync} from 'node:child_process'
import {join} from 'node:path'
import {H} from '../src/stations.mjs'
execFileSync(process.execPath,[join(H,'bench/replay-field.mjs'),'--check'],{stdio:'inherit'})
