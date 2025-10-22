import { readFile } from "fs/promises";
import { resolve } from "path";


// Memory access

// ---------- MemCtx: no closure over DataView ----------
class MemCtx {
  constructor(memory) {
    this.memory = memory;
    this._buf = null;
    this._dv  = null;
    this._m8 = null;
  }
  refreshIfNeeded() {
    if (this._buf !== this.memory.buffer) {
      this._buf = this.memory.buffer;
      this._dv  = new DataView(this._buf);
      this._m8 = new Uint8Array(this._buf);
    }
  }
  dv() {
    this.refreshIfNeeded();
    return this._dv;
  }
  m8() {
    this.refreshIfNeeded();
    return this._m8;
  }
  memclear(ptr, byteLength) {
    this.refreshIfNeeded();
    const u8 = new Uint8Array(this.memory.buffer, ptr, byteLength);
    u8.fill(0);
  }
  strlenAt(ptr, max = 1 << 20) {
    if (!ptr) return 0;
    this.refreshIfNeeded();
    const u8 = this._m8;
    const start = ptr >>> 0;
    const end = Math.min(u8.length, start + max);
    let p = start;
    while (p < end && u8[p] !== 0) p++;
    return p - start;
  }
  writeCString(dstPtr, cap, str) {
    const bytes = new TextEncoder().encode(str);
    this.refreshIfNeeded();
    const u8 = new Uint8Array(this.dv().buffer, dstPtr >>> 0, cap >>> 0);
    const n = Math.min(bytes.length, Math.max(0, u8.length - 1));
    u8.set(bytes.subarray(0, n), 0);
    u8[n] = 0;
    return n;
  }
  readCString(ptr) {
    this.refreshIfNeeded();
    if (!ptr) return "";
    var memoryView = this._m8;
    let s = "";
    for (let i = ptr; memoryView[i] !== 0; i++) s += String.fromCharCode(memoryView[i]);
    return s;
  }
  // hot-swap to another module's memory if needed
  setMemory(memory) { this.memory = memory; this._buf = null; this._dv = null; this._m8 = null; }
}

const CVAR_FLAG_ENGINE_MIRROR = 1 << 30;


/** Manager that ONLY tracks cvar_t structs in module memory. */
class CvarManager {
  /**
   * @param {MemCtx} ctx  (must expose ctx.dv(), ctx._m8, ctx.writeCString(ptr, cap, str))
   * @param {{alloc?:(n:number)=>number, free?:(p:number)=>void}} [opts]
   */
  constructor(ctx, instance) {
    this.ctx = ctx;
    const ex = instance.exports;
    this.alloc = ((n) => ex.HL_Alloc(n >>> 0) >>> 0);
    this.free  = ((p) => ex.HL_Free(p >>> 0));
    /** @type {Map<string, {
     *   offset_of_cvar:number,
     *   offset_of_string_value:number,
     *   length_of_string_value:number,
     *   flags:number,
     *   _owned:boolean,          // manager allocated/owns cvar + strings
     *   _namePtr:number, _nameCap:number,
     *   _strPtr:number,  _strCap:number
     * }>} */
    this.table = new Map();
    this._te = new TextEncoder(); // reuse encoder
  }

  /** Internal: ensure the string buffer can hold `str`. Grows if owned. */
  _ensureStringCapacity(entry, str) {

    const needed = this._te.encode(str).length + 1;

    // If we already own the string, grow if needed
    if (entry._ownsString) 
    {
      if (entry._strCap >= needed) return entry._strCap;
      const newCap = Math.floor(needed * 1.5) + 16;
      const newPtr = this.alloc(newCap);
      if (!newPtr) throw new Error("HL_Alloc failed (grow cvar string)");

      // update struct.string to new buffer
      const cv = cvar_t.view(entry.offset_of_cvar, this.ctx);
      if (entry._strPtr) this.free?.(entry._strPtr);
      entry._strPtr = newPtr >>> 0;
      entry._strCap = newCap >>> 0;
      entry.offset_of_string_value = entry._strPtr;
      cv.string = entry._strPtr;
      return entry._strCap;
    }

    // Not owned yet: upgrade on write (allocate fresh buffer, repoint string)
    const cap = Math.floor(needed * 1.3) + 16;
    const ptr = this.alloc(cap);
    if (!ptr) throw new Error("HL_Alloc failed (cvar string upgrade)");

    const cv = cvar_t.view(entry.offset_of_cvar, this.ctx);
    cv.string = ptr >>> 0; // repoint struct to our writable buffer

    entry._ownsString = true;
    entry._strPtr = ptr >>> 0;
    entry._strCap = cap >>> 0;
    entry.offset_of_string_value = entry._strPtr;

    return cap;
  }

  /** registers an existing cvar in module memory (we don't own it) */
  registerCvar(name, offset) {
    this.ctx.refreshIfNeeded();
    const cv = cvar_t.view(offset >>> 0, this.ctx);
    const strPtr = cv.string >>> 0;
    const len = this.ctx.strlenAt(strPtr);
    const entry = {
      offset_of_cvar: offset >>> 0,
      offset_of_string_value: strPtr,
      length_of_string_value: len,
      flags: cv.flags | 0,
      _ownsStruct: false,       // belongs to whoever created it
      _ownsString: false,       // current string may be const/interned
      _strPtr: strPtr,
      _strCap: len + 1,         // conservative cap (we will upgrade on write)
    };
    this.table.set(name, entry);
    return entry;
  }

  /**
   * registers a manager-owned, engine-mirrored cvar
   * (allocates cvar_t + name/string via HL_Alloc; flagged so we can free)
   */
  registerCvarEngine(name, { initialValue = "", flags = 0 } = {}) {
    this.ctx.refreshIfNeeded();

    // name buffer (owned / optional to track)
    const nameBytes = this._te.encode(name);
    const nameCap = Math.floor((nameBytes.length + 1) * 1.3) + 8;
    const namePtr = this.alloc(nameCap);
    if (!namePtr) throw new Error("HL_Alloc failed (cvar name)");
    this.ctx.writeCString(namePtr, nameCap, name);

    // string buffer
    const valBytes = this._te.encode(initialValue);
    const strCap = Math.floor((valBytes.length + 1) * 1.3) + 16;
    const strPtr = this.alloc(strCap);
    if (!strPtr) throw new Error("HL_Alloc failed (cvar string)");
    const wrote = this.ctx.writeCString(strPtr, strCap, initialValue);

    // struct
    const cvarPtr = this.alloc(cvar_t.SIZE);
    if (!cvarPtr) throw new Error("HL_Alloc failed (cvar_t)");
    const cv = cvar_t.view(cvarPtr, this.ctx);
    cv.name   = namePtr >>> 0;
    cv.string = strPtr >>> 0;
    cv.flags  = (flags | CVAR_FLAG_ENGINE_MIRROR) | 0;
    cv.value  = parseFloat(initialValue) || 0;
    cv.next   = 0;

    const entry = {
      offset_of_cvar: cvarPtr >>> 0,
      offset_of_string_value: strPtr >>> 0,
      length_of_string_value: wrote,
      flags: cv.flags | 0,

      _ownsStruct: true,
      _ownsString: true,
      _namePtr: namePtr >>> 0, _nameCap: nameCap >>> 0,
      _strPtr: strPtr >>> 0,  _strCap: strCap >>> 0,
    };
    this.table.set(name, entry);
    return entry;
  }

  /** returns the cvar entry or null */
  getCvar(name) {
    return this.table.get(name) ?? null;
  }

  /** sets the cvar's string value and updates the struct's .value */
  setCvar(name, value) {
    const entry = this.table.get(name);
    if (!entry) throw new Error(`cvar not registered: ${name}`);

    // grow if needed (owned only)
    const cap = this._ensureStringCapacity(entry, value);

    // write the new value (cap is either owned cap or conservative capacity pre-upgrade)
    const writeCap = entry._ownsString ? cap : (entry.length_of_string_value + 1);
    const wrote = this.ctx.writeCString(entry.offset_of_string_value, writeCap, value);
    entry.length_of_string_value = wrote;

    // update numeric .value (HL behavior: parse from string)
    const cv = cvar_t.view(entry.offset_of_cvar, this.ctx);
    cv.value = parseFloat(value) || 0;
    entry.flags = cv.flags | 0;
    return entry;
  }

  /** sets numeric value (mirrored as string) */
  setCvarFloat(name, floatValue) {
    const s = Number.isFinite(floatValue) ? String(floatValue) : "0";
    return this.setCvar(name, s);
  }

  /** optional: free manager-owned allocations for a mirrored cvar */
  freeOwned(name) {
    const e = this.table.get(name);
    if (!e) return;
    // Only free what we own
    if (e._ownsString && e._strPtr) this.free?.(e._strPtr);
    if (e._ownsStruct) {
      if (e._namePtr) this.free?.(e._namePtr);
      if (e.offset_of_cvar) this.free?.(e.offset_of_cvar);
    }
    this.table.delete(name);
  }
}

// ---------- Primitives & helpers ----------
const PRIMS = {
  i8:{size:1,align:1, get:(dv,o)=>dv.getInt8(o),               set:(dv,o,v)=>dv.setInt8(o,v)},
  u8:{size:1,align:1, get:(dv,o)=>dv.getUint8(o),              set:(dv,o,v)=>dv.setUint8(o,v)},
  i16:{size:2,align:2, get:(dv,o)=>dv.getInt16(o,true),        set:(dv,o,v)=>dv.setInt16(o,v,true)},
  u16:{size:2,align:2, get:(dv,o)=>dv.getUint16(o,true),       set:(dv,o,v)=>dv.setUint16(o,v,true)},
  i32:{size:4,align:4, get:(dv,o)=>dv.getInt32(o,true),        set:(dv,o,v)=>dv.setInt32(o,v,true)},
  u32:{size:4,align:4, get:(dv,o)=>dv.getUint32(o,true),       set:(dv,o,v)=>dv.setUint32(o,v,true)},
  f32:{size:4,align:4, get:(dv,o)=>dv.getFloat32(o,true),      set:(dv,o,v)=>dv.setFloat32(o,v,true)},
  f64:{size:8,align:8, get:(dv,o)=>dv.getFloat64(o,true),      set:(dv,o,v)=>dv.setFloat64(o,v,true)},
};
const PTR = 'u32';              // wasm32
const qboolean = 'i32';
const string_t = 'i32';
const byte = 'u8';

const alignUp = (n,a)=> (n + (a-1)) & ~(a-1);

function sizeOf(kind){
  if (typeof kind === 'string') return PRIMS[kind].size;
  if (kind.ptr) return PRIMS[PTR].size;
  if (kind.array) return sizeOf(kind.array) * kind.count;
  if (kind.struct) return kind.struct.SIZE;
  throw new Error('sizeOf: unknown kind');
}
function alignOf(kind){
  if (typeof kind === 'string') return PRIMS[kind].align;
  if (kind.ptr) return PRIMS[PTR].align;
  if (kind.array) return alignOf(kind.array);
  if (kind.struct) return kind.struct.ALIGN;
  throw new Error('alignOf: unknown kind');
}

function readAt(kind, off, ctx){
  const dv = ctx.dv();
  if (typeof kind === 'string') return PRIMS[kind].get(dv, off);
  if (kind.ptr) return PRIMS[PTR].get(dv, off);
  if (kind.array) {
    const elem = kind.array, n = kind.count;
    if (typeof elem === 'string') {
      switch (elem) {
        case 'i8':  return new Int8Array (dv.buffer, off, n);
        case 'u8':  return new Uint8Array(dv.buffer, off, n);
        case 'i16': return new Int16Array(dv.buffer, off, n);
        case 'u16': return new Uint16Array(dv.buffer, off, n);
        case 'i32': return new Int32Array(dv.buffer, off, n);
        case 'u32': return new Uint32Array(dv.buffer, off, n);
        case 'f32': return new Float32Array(dv.buffer, off, n);
        case 'f64': return new Float64Array(dv.buffer, off, n);
      }
    }
    // array of structs or mixed types
    return { length:n, at(i){ if(i<0||i>=n) throw RangeError('index'); return readAt(elem, off + i*sizeOf(elem), ctx); } };
  }
  if (kind.struct) return kind.struct.view(off, ctx);
  throw new Error('readAt: unknown kind');
}
function writeAt(kind, off, val, ctx){
  const dv = ctx.dv();
  if (typeof kind === 'string') return PRIMS[kind].set(dv, off, val);
  if (kind.ptr) return PRIMS[PTR].set(dv, off, val >>> 0);
  if (kind.array) {
    const elem = kind.array, n = kind.count;
    if (typeof elem === 'string' && ArrayBuffer.isView(val)) {
      const ta = readAt(kind, off, ctx);
      ta.set(val.subarray(0, Math.min(n, val.length)));
      return;
    }
    for (let i=0; i<Math.min(n, val?.length ?? 0); i++) {
      writeAt(elem, off + i*sizeOf(elem), val[i], ctx);
    }
    return;
  }
  if (kind.struct) {
    const S = kind.struct;
    if (val && typeof val === 'object') {
      for (const f of S.__fields) {
        if (val[f.name] !== undefined)
          writeAt(f.kind, off + f.off, val[f.name], ctx);
      }
      return;
    }
  }
  throw new Error('writeAt: unknown kind');
}

// ---------- makeStruct (ctx-driven) ----------
function makeStruct(fieldDefs, opts = {}) {
  let offset = 0, maxAlign = 1;
  const OFF = {};
  const fields = [];

  for (const { name, kind } of fieldDefs) {
    const a = alignOf(kind);
    maxAlign = Math.max(maxAlign, a);
    offset = alignUp(offset, a);
    OFF[name] = offset;
    fields.push({ name, kind, off: offset });
    offset += sizeOf(kind);
  }
  const SIZE  = alignUp(offset, maxAlign);
  const ALIGN = maxAlign;

  function view(ptr, ctx) {
    // The trick: getters use `this.__ptr` / `this.__ctx` so we can rebase later.
    const v = Object.create(null);

    // hidden, writable pointer + ctx
    Object.defineProperty(v, '__ptr', { value: ptr >>> 0, writable: true, enumerable: false });
    Object.defineProperty(v, '__ctx', { value: ctx,        writable: true, enumerable: false });

    // slide/rebase without recreating the view
    Object.defineProperty(v, 'rebase', {
      value(newPtr) { this.__ptr = (newPtr >>> 0); return this; }, enumerable: false
    });
    Object.defineProperty(v, 'slide',  {
      value(deltaBytes) { this.__ptr = (this.__ptr + deltaBytes) >>> 0; return this; }, enumerable: false
    });

    // optional: retarget to a different ctx (new memory)
    Object.defineProperty(v, 'setCtx', {
      value(newCtx) { this.__ctx = newCtx; return this; }, enumerable: false
    });

    // define fields; use `this.__ptr` instead of captured `ptr`
    for (const f of fields) {
      Object.defineProperty(v, f.name, {
        get() { return readAt(f.kind, this.__ptr + f.off, this.__ctx); },
        set(val) { writeAt(f.kind, this.__ptr + f.off, val, this.__ctx); },
        enumerable: true,
      });
    }

    return v;
  }

  return { NAME: opts.name ?? 'anon', SIZE, ALIGN, OFF, view, __fields: fields };
}

function dumpStruct(view, opts = {}, indent = 0) {
  const { maxDepth = 2, ctx = view.__ctx } = opts;
  const S = view.__proto__.constructor?.struct ?? null; // fallback if needed
  const structDef = view.__struct || view.__def || view.constructor.__def || view.__proto__.constructor.__def || view.__proto__.constructor || null;
  const fields = (view.__def ?? view.__struct ?? view.__proto__?.constructor?.__fields ?? view.__proto__?.constructor?.__fields) || view.__fields || (view.__def ?? {}).__fields || (view.__proto__?.constructor?.__fields ?? view.__proto__?.__fields ?? view.__fields);

  const meta = view.__def || view.__struct || view.__proto__?.constructor || view.constructor;

  const arr = meta?.__fields || [];
  const pad = ' '.repeat(indent);

  for (const f of arr) {
    const val = view[f.name];
    const kind = f.kind;
    const type =
      typeof kind === 'string'
        ? kind
        : kind.struct
        ? kind.struct.NAME
        : kind.array
        ? `${typeof kind.array === 'string' ? kind.array : kind.array.struct.NAME}[${kind.count}]`
        : kind.ptr
        ? 'ptr'
        : 'unknown';

    if (kind.struct && indent / 2 < maxDepth) {
      console.log(`${pad}${f.name} (${type}) @${f.off}`);
      dumpStruct(val, { maxDepth, ctx }, indent + 2);
    } else if (kind.array && typeof kind.array === 'string') {
      const arrView = val;
      const preview = Array.from(arrView.slice(0, Math.min(8, arrView.length)));
      console.log(`${pad}${f.name} (${type}) = [${preview.join(', ')}${arrView.length > 8 ? ', …' : ''}]`);
    } else {
      console.log(`${pad}${f.name} (${type}) =`, val);
    }
  }
}

// ---------- Your types (ctx-based, no captured dv) ----------
const vec3_t = makeStruct([
  {name:'x', kind:'f32'}, {name:'y', kind:'f32'}, {name:'z', kind:'f32'}
], {name:'vec3_t'});

const link_t = makeStruct([
  {name:'prev', kind:{ptr:true}}, // edict_t*
  {name:'next', kind:{ptr:true}}, // edict_t*
], {name:'link_t'});

const KeyValueData_s = makeStruct([
  {name:'szClassName', kind:{ptr:true}}, // const char*
  {name:'szKeyName', kind:{ptr:true}}, // const char*
  {name:'szValue', kind:{ptr:true}}, // const char*
  {name:'handled', kind:'i32'},
], {name:'KeyValueData_s'});

const cvar_t = makeStruct([
  { name: 'name',   kind: { ptr: true } }, // const char*
  { name: 'string', kind: { ptr: true } }, // char*
  { name: 'flags',  kind: 'i32' },
  { name: 'value',  kind: 'f32' },
  { name: 'next',   kind: { ptr: true } }, // cvar_t*
], { name: 'cvar_t' });

const MAX_ENT_LEAFS = 48; // adjust if different

const entvars_t = makeStruct([
  {name:'classname', kind:string_t},
  {name:'globalname', kind:string_t},

  {name:'origin', kind:{struct:vec3_t}},
  {name:'oldorigin', kind:{struct:vec3_t}},
  {name:'velocity', kind:{struct:vec3_t}},
  {name:'basevelocity', kind:{struct:vec3_t}},
  {name:'clbasevelocity', kind:{struct:vec3_t}},
  {name:'movedir', kind:{struct:vec3_t}},

  {name:'angles', kind:{struct:vec3_t}},
  {name:'avelocity', kind:{struct:vec3_t}},
  {name:'punchangle', kind:{struct:vec3_t}},
  {name:'v_angle', kind:{struct:vec3_t}},

  {name:'endpos', kind:{struct:vec3_t}},
  {name:'startpos', kind:{struct:vec3_t}},
  {name:'impacttime', kind:'f32'},
  {name:'starttime',  kind:'f32'},

  {name:'fixangle', kind:'i32'},
  {name:'idealpitch', kind:'f32'},
  {name:'pitch_speed', kind:'f32'},
  {name:'ideal_yaw', kind:'f32'},
  {name:'yaw_speed', kind:'f32'},

  {name:'modelindex', kind:'i32'},
  {name:'model', kind:string_t},
  {name:'viewmodel', kind:'i32'},
  {name:'weaponmodel', kind:'i32'},

  {name:'absmin', kind:{struct:vec3_t}},
  {name:'absmax', kind:{struct:vec3_t}},
  {name:'mins',   kind:{struct:vec3_t}},
  {name:'maxs',   kind:{struct:vec3_t}},
  {name:'size',   kind:{struct:vec3_t}},

  {name:'ltime', kind:'f32'},
  {name:'nextthink', kind:'f32'},

  {name:'movetype', kind:'i32'},
  {name:'solid', kind:'i32'},

  {name:'skin', kind:'i32'},
  {name:'body', kind:'i32'},
  {name:'effects', kind:'i32'},
  {name:'gravity', kind:'f32'},
  {name:'friction', kind:'f32'},

  {name:'light_level', kind:'i32'},

  {name:'sequence', kind:'i32'},
  {name:'gaitsequence', kind:'i32'},
  {name:'frame', kind:'f32'},
  {name:'animtime', kind:'f32'},
  {name:'framerate', kind:'f32'},
  {name:'controller', kind:{array:byte, count:4}},
  {name:'blending',   kind:{array:byte, count:2}},

  {name:'scale', kind:'f32'},
  {name:'rendermode', kind:'i32'},
  {name:'renderamt', kind:'f32'},
  {name:'rendercolor', kind:{struct:vec3_t}},
  {name:'renderfx', kind:'i32'},

  {name:'health', kind:'f32'},
  {name:'frags', kind:'f32'},
  {name:'weapons', kind:'i32'},
  {name:'takedamage', kind:'f32'},

  {name:'deadflag', kind:'i32'},
  {name:'view_ofs', kind:{struct:vec3_t}},

  {name:'button', kind:'i32'},
  {name:'impulse', kind:'i32'},

  {name:'chain',        kind:{ptr:true}},
  {name:'dmg_inflictor',kind:{ptr:true}},
  {name:'enemy',        kind:{ptr:true}},
  {name:'aiment',       kind:{ptr:true}},
  {name:'owner',        kind:{ptr:true}},
  {name:'groundentity', kind:{ptr:true}},

  {name:'spawnflags', kind:'i32'},
  {name:'flags', kind:'i32'},

  {name:'colormap', kind:'i32'},
  {name:'team', kind:'i32'},

  {name:'max_health', kind:'f32'},
  {name:'teleport_time', kind:'f32'},
  {name:'armortype', kind:'f32'},
  {name:'armorvalue', kind:'f32'},
  {name:'waterlevel', kind:'i32'},
  {name:'watertype', kind:'i32'},

  {name:'target', kind:string_t},
  {name:'targetname', kind:string_t},
  {name:'netname', kind:string_t},
  {name:'message', kind:string_t},

  {name:'dmg_take', kind:'f32'},
  {name:'dmg_save', kind:'f32'},
  {name:'dmg', kind:'f32'},
  {name:'dmgtime', kind:'f32'},

  {name:'noise',  kind:string_t},
  {name:'noise1', kind:string_t},
  {name:'noise2', kind:string_t},
  {name:'noise3', kind:string_t},

  {name:'speed', kind:'f32'},
  {name:'air_finished', kind:'f32'},
  {name:'pain_finished', kind:'f32'},
  {name:'radsuit_finished', kind:'f32'},

  {name:'pContainingEntity', kind:{ptr:true}},

  {name:'playerclass', kind:'i32'},
  {name:'maxspeed', kind:'f32'},

  {name:'fov', kind:'f32'},
  {name:'weaponanim', kind:'i32'},

  {name:'pushmsec', kind:'i32'},

  {name:'bInDuck', kind:'i32'},
  {name:'flTimeStepSound', kind:'i32'},
  {name:'flSwimTime', kind:'i32'},
  {name:'flDuckTime', kind:'i32'},
  {name:'iStepLeft', kind:'i32'},
  {name:'flFallVelocity', kind:'f32'},

  {name:'gamestate', kind:'i32'},
  {name:'oldbuttons', kind:'i32'},
  {name:'groupinfo', kind:'i32'},

  {name:'iuser1', kind:'i32'},
  {name:'iuser2', kind:'i32'},
  {name:'iuser3', kind:'i32'},
  {name:'iuser4', kind:'i32'},
  {name:'fuser1', kind:'f32'},
  {name:'fuser2', kind:'f32'},
  {name:'fuser3', kind:'f32'},
  {name:'fuser4', kind:'f32'},
  {name:'vuser1', kind:{struct:vec3_t}},
  {name:'vuser2', kind:{struct:vec3_t}},
  {name:'vuser3', kind:{struct:vec3_t}},
  {name:'vuser4', kind:{struct:vec3_t}},
  {name:'euser1', kind:{ptr:true}},
  {name:'euser2', kind:{ptr:true}},
  {name:'euser3', kind:{ptr:true}},
  {name:'euser4', kind:{ptr:true}},
], {name:'entvars_t'});

const edict_s = makeStruct([
  {name:'free',         kind:qboolean},
  {name:'serialnumber', kind:'i32'},
  {name:'area',         kind:{struct:link_t}},
  {name:'headnode',     kind:'i32'},
  {name:'num_leafs',    kind:'i32'},
  {name:'leafnums',     kind:{array:'i16', count:48}}, // MAX_ENT_LEAFS
  {name:'freetime',     kind:'f32'},
  {name:'pvPrivateData',kind:{ptr:true}},
  {name:'v',            kind:{struct:entvars_t}},
], {name:'edict_s'});


const globalvars_t = makeStruct([
  // times / flags
  { name:'time',             kind:'f32' },
  { name:'frametime',        kind:'f32' },
  { name:'force_retouch',    kind:'f32' },

  // map identifiers (string table indices)
  { name:'mapname',          kind:string_t },
  { name:'startspot',        kind:string_t },

  // gameplay/mode flags (HL uses float for these)
  { name:'deathmatch',       kind:'f32' },
  { name:'coop',             kind:'f32' },
  { name:'teamplay',         kind:'f32' },
  { name:'serverflags',      kind:'f32' },
  { name:'found_secrets',    kind:'f32' },

  // view axes
  { name:'v_forward',        kind:{ struct: vec3_t } },
  { name:'v_up',             kind:{ struct: vec3_t } },
  { name:'v_right',          kind:{ struct: vec3_t } },

  // trace results
  { name:'trace_allsolid',   kind:'f32' },
  { name:'trace_startsolid', kind:'f32' },
  { name:'trace_fraction',   kind:'f32' },
  { name:'trace_endpos',     kind:{ struct: vec3_t } },
  { name:'trace_plane_normal', kind:{ struct: vec3_t } },
  { name:'trace_plane_dist', kind:'f32' },
  { name:'trace_ent',        kind:{ ptr:true } },  // edict_t *
  { name:'trace_inopen',     kind:'f32' },
  { name:'trace_inwater',    kind:'f32' },
  { name:'trace_hitgroup',   kind:'i32' },
  { name:'trace_flags',      kind:'i32' },

  // level / engine
  { name:'changelevel',      kind:'i32' },
  { name:'cdAudioTrack',     kind:'i32' },
  { name:'maxClients',       kind:'i32' },
  { name:'maxEntities',      kind:'i32' },

  // string base + save data pointers
  { name:'pStringBase',      kind:{ ptr:true } },  // const char *
  { name:'pSaveData',        kind:{ ptr:true } },  // void * (SAVERESTOREDATA *)

  // landmark offset
  { name:'vecLandmarkOffset', kind:{ struct: vec3_t } },
], { name:'globalvars_t' });

//


// load_server.js
async function loadServer(path, { log = true } = {}) {
  const wasmPath = resolve(process.cwd(), path);
  const wasmBytes = await readFile(wasmPath);

  let memoryCtx = null;
  let memoryView = null;

  // tiny logger helpers
  const L = (...a) => log && console.log(...a);
  const noop    = (name) => (...args) => { L(`engine.${name}(${args.map(x=>x|0).join(", ")})`); };
  const ret0i32 = (name) => (...args) => { L(`engine.${name} -> 0`); return 0|0; };
  const ret0f32 = (name) => (...args) => { L(`engine.${name} -> 0.0f`); return Math.fround(0); };

  // Engine state
  const EdictLimit = 8192;
  var globalOffset = 0;
  var entOffset = 0;
  var entEnd = 0;
  var cmdScratchOffset = 0;
  var cmdArgc = 0;
  var simTime = 0.0;
  var entList = [];

  function resolveEdictNumber(ptr)
  {
    if (ptr >= entOffset && ptr < entEnd)
    {
      return Math.floor((ptr - entOffset) / edict_s.SIZE);
    }
    else
    {
      return -1;
    }
  }

  function resolveEdictView(ptr)
  {
    var num = resolveEdictNumber(ptr);
    return num >= 0 ? edict_s.view(entOffset + edict_s.SIZE * num, memoryCtx) : null;
  }

  function initEdicts()
  {
    var itr = edict_s.view(entOffset, memoryCtx);
    for (var i=0; i<EdictLimit; i++)
    {
      itr.rebase(entOffset + (i * edict_s.SIZE));
      itr.free = true;
    }
  }

  function getFreeEdict()
  {
    var itr = edict_s.view(entOffset, memoryCtx);
    for (var i=0; i<EdictLimit; i++)
    {
      itr.rebase(entOffset + (i * edict_s.SIZE));
      if (itr.free)
      {
        return itr;
      }
    }
    return null;
  }

  function freeEdict(edict_view)
  {
    var idx = entList.indexOf(edict_view.__ptr);
    if (idx >= 0)
    {
      entList.splice(idx, 1);
    }

    edict_view.free = true;
    edict_view.serialnumber = edict_view.serialnumber + 1;
    edict_view.freetime = simTime;
    memoryCtx.memclear(edict_view.__ptr + edict_s.OFF.v, entvars_t.SIZE);
    var ev = entvars_t.view(edict_view.__ptr + edict_s.OFF.v, memoryCtx);
    ev.pContainingEntity = edict_view.__ptr;
  }

  var spawnThunk = null;
  var HL_Alloc = null;
  var HL_Free = null;
  var cvarMgr = null;
  var dumpEdict = null;
  var stringBase = null;
  var globalsView = null;
  var enc = new TextEncoder();
  var kvdOffset = null;
  let kvdView = null;
  let kvdClassNameBuffer = null;
  let kvdNameBuffer = null;
  let kvdValueBuffer = null;
  const allowedEntitySearchKeys = ['classname', 'model', 'viewmodel', 'weaponmodel', 'netname', 'target', 'targetname', 'message', 'noise', 'noise1', 'noise2', 'noise3', 'globalname'];

  function setKVD(classname, keyname, value)
  {
    if (typeof classname === 'string') {
      kvdView.szClassName = kvdClassNameBuffer;
      memoryCtx.writeCString(kvdClassNameBuffer, 1024, classname);
    } else {
      kvdView.szClassName = classname;
    }
    if (typeof keyname === 'string') {
      kvdView.szKeyName = kvdNameBuffer;
      memoryCtx.writeCString(kvdNameBuffer, 1024, keyname);
    } else {
      kvdView.szKeyName = keyname;
    }
    if (typeof value === 'string') {
      kvdView.szValue = kvdValueBuffer;
      memoryCtx.writeCString(kvdValueBuffer, 1024, value);
    } else {
      kvdView.szValue = value;
    }
    return kvdOffset;
  }

  // Engine exports
  const engine = {
    // int returns
    PrecacheModel: ret0i32("PrecacheModel"),
    PrecacheSound: ret0i32("PrecacheSound"),
    ModelIndex:    ret0i32("ModelIndex"),
    ModelFrames:   ret0i32("ModelFrames"),
    GetEntityIllum:ret0i32("GetEntityIllum"),
    FindEntityInSphere:ret0i32("FindEntityInSphere"),
    EntIsOnFloor:  ret0i32("EntIsOnFloor"),
    DropToFloor:   ret0i32("DropToFloor"),
    WalkMove:      ret0i32("WalkMove"),
    DecalIndex:    ret0i32("DecalIndex"),
    PointContents: ret0i32("PointContents"),
    CVarGetFloat: function(name) {
      var cv = cvarMgr.getCvar(memoryCtx.readCString(name));
      if (cv)
      {
        return cv.value;
      }
      return 0;
    },
    CVarGetString: function(name) {
      var cv = cvarMgr.getCvar(memoryCtx.readCString(name));
      if (cv)
      {
        return cv.string;
      }
      return 0;
    },
    GetPlayerAuthId:  ret0f32("GetPlayerAuthId"),
    CreateNamedEntity: function(class_ptr) {
      console.log("CreateNamedEntity:",class_ptr);
      var newEdict = getFreeEdict();
      if (newEdict == null)
        return 0;
      newEdict.free = false;
      console.log('Clear ent ofs', edict_s.OFF.v, 'size', entvars_t.SIZE);
      memoryCtx.memclear(newEdict.__ptr + edict_s.OFF.v, entvars_t.SIZE);
      entList.push(newEdict.__ptr);
      var ev = entvars_t.view(newEdict.__ptr + edict_s.OFF.v, memoryCtx);
      ev.pContainingEntity = newEdict.__ptr;
      ev.classname = class_ptr;
      // Ok, how this works is we need to call the entity function
      const class_str = memoryCtx.readCString(class_ptr + stringBase);
      console.log('NEWEDICT DUMP AS FOLLOWS...')
      dumpEdict(newEdict.__ptr);
      console.log('Call spawnThunk.... klass=' + class_str);
      if (spawnThunk(class_ptr + stringBase, newEdict.__ptr + edict_s.OFF.v) == 0)
      {
        console.log('Failed to spawn entity');
        return 0;
      }
      else
      {
        return newEdict.__ptr;
      }
    },
    FindEntityByString: function(ptr_searchAfter, ptr_field, ptr_value) {
      var field = memoryCtx.readCString(ptr_field);
      var value = memoryCtx.readCString(ptr_value);
      console.log('FindEntityByString', field, value)

      if (allowedEntitySearchKeys.indexOf(field) < 0)
      {
        return 0;
      }

      var idxAfter = entList.indexOf(ptr_searchAfter);
      if (idxAfter < 0 && ptr_searchAfter != 0)
      {
        return 0;
      }
      else if (idxAfter < 0)
      {
        idxAfter = 0;
      }
      else
      {
        idxAfter += 1;
      }

      var itr = entvars_t.view(entOffset, memoryCtx);
      for (var i=idxAfter; i<entList.length; i++)
      {
        itr.rebase(entList[i] + edict_s.OFF.v);
        var itrValue = memoryCtx.readCString(itr[field] + stringBase);
        if (itrValue == value)
        {
          console.log('Found entity', entList[i]);
          return entList[i];
        }
      }

      return 0;
    },
    FindClientInPVS:   ret0i32("FindClientInPVS"),
    EntitiesInPVS:     ret0i32("EntitiesInPVS"),
    CreateEntity: function() {
      var newEdict = getFreeEdict();
      if (newEdict == null)
        return 0;
      newEdict.free = false;
      memoryCtx.memclear(newEdict.__ptr + edict_s.OFF.v, entvars_t.SIZE);
      var ev = entvars_t.view(newEdict.__ptr + edict_s.OFF.v, memoryCtx);
      ev.pContainingEntity = newEdict.__ptr;
      entList.push(newEdict.__ptr);
      return newEdict.__ptr;
    },
    TraceMonsterHull:  ret0i32("TraceMonsterHull"),
    TraceHull:         ret0i32("TraceHull"),
    TraceModel:        ret0i32("TraceModel"),
    TraceTexture:      ret0i32("TraceTexture"),
    GetAimVector:      ret0i32("GetAimVector"),
    RegUserMsg:        ret0i32("RegUserMsg"),
    //FunctionFromName:  ret0i32("FunctionFromName"),
    //NameForFunction:   ret0i32("NameForFunction"),
    Cmd_Args:          ret0i32("Cmd_Args"),
    Cmd_Argv:          ret0i32("Cmd_Argv"),
    Cmd_Argc:          ret0i32("Cmd_Argc"),
    PvAllocEntPrivateData: function(edict_ptr, sz) {
      var view = resolveEdictView(edict_ptr);
      console.log('PvAllocEntPrivateData', edict_ptr, sz);
      if (view)
      {
        if (view.pvPrivateData)
        {
          HL_Free(view.pvPrivateData);
          view.pvPrivateData = 0;
        }
        view.pvPrivateData = HL_Alloc(sz);
        return view.pvPrivateData;
      }
      return null;
    },
    PvEntPrivateData: function(edict_ptr) {
      console.log('PvEntPrivateData', edict_ptr);
      var view = resolveEdictView(edict_ptr);
      return view ? view.pvPrivateData : null;
    },
    SzFromIndex: function(ptr) {
      return stringBase + ptr;
    },
    AllocString: function(ptr) {
      var raw = memoryCtx.readCString(ptr);
      var normalized = raw.replace(/\\n/g, "\n");
      var bytes = enc.encode(normalized);
      var cap   = bytes.length + 1;
      var module_ptr = HL_Alloc(cap);
      memoryCtx.writeCString(module_ptr, cap, normalized);
      return module_ptr - stringBase;
    },
    //GetVarsOfEnt:      ret0i32("GetVarsOfEnt"),
    PEntityOfEntOffset: function(ent_offset) {
      return entOffset + ent_offset;
    },
    EntOffsetOfPEntity: function(edict_ptr) {
      return edict_ptr - entOffset;
    },
    IndexOfEdict: function(edict_ptr) {
      return (edict_ptr - entOffset) / edict_e.SIZE;
    },
    PEntityOfEntIndex: function(edict_index) {
      return entOffset + (edict_s.SIZE * edict_index);
    },
    FindEntityByVars: function(vars_ptr) {
      var offset = vars_ptr - edict_s.OFF.v;
      return (offset >= entOffset && offset < entEnd) ? offset : 0;
    },
    GetModelPtr:       ret0i32("GetModelPtr"),
    DecalIndex:        ret0i32("DecalIndex"),
    PointContents:     ret0i32("PointContents"),
    CVarGetPointer: function(name) {
      var cv = cvarMgr.getCvar(name);
      if (cv)
      {
        return cv.offset_of_cvar;
      }
      return 0;
    },
    RandomLong: function(low, high){
      const minCeiled = Math.ceil(low);
      const maxFloored = Math.floor(high);
      return Math.floor(Math.random() * (maxFloored - minCeiled) + minCeiled);
    },
    LoadFileForMe:     ret0i32("LoadFileForMe"),
    CompareFileTime:   ret0i32("CompareFileTime"),
    GetGameDir:        ret0i32("GetGameDir"),
    CreateFakeClient:  ret0i32("CreateFakeClient"),
    NumberOfEntities: function(){
      return entList.length;
    },
    GetInfoKeyBuffer:  ret0i32("GetInfoKeyBuffer"),
    InfoKeyValue:      ret0i32("InfoKeyValue"),
    IsMapValid:        ret0i32("IsMapValid"),
    PrecacheGeneric:   ret0i32("PrecacheGeneric"),
    GetPlayerUserId:   ret0i32("GetPlayerUserId"),
    IsDedicatedServer: ret0i32("IsDedicatedServer"),
    GetPlayerWONId:    ret0i32("GetPlayerWONId"),
    GetPhysicsKeyValue:ret0i32("GetPhysicsKeyValue"),
    GetPhysicsInfoString: ret0i32("GetPhysicsInfoString"),
    DeltaFindField:    ret0i32("DeltaFindField"),
    CreateInstancedBaseline: ret0i32("CreateInstancedBaseline"),
    GetCurrentPlayer:  ret0i32("GetCurrentPlayer"),
    CanSkipPlayer:     ret0i32("CanSkipPlayer"),
    Voice_GetClientListening: ret0i32("Voice_GetClientListening"),
    CheckParm:         ret0i32("CheckParm"),
    PEntityOfEntIndexAllEntities: ret0i32("PEntityOfEntIndexAllEntities"),
    GetFileSize:       ret0i32("GetFileSize"),
    GetApproxWavePlayLen: ret0i32("GetApproxWavePlayLen"),
    IsCareerMatch:     ret0i32("IsCareerMatch"),
    GetLocalizedStringLength: ret0i32("GetLocalizedStringLength"),
    GetTimesTutorMessageShown: ret0i32("GetTimesTutorMessageShown"),

    // float returns
    VecToYaw:          ret0f32("VecToYaw"),
    RandomFloat: function(low, high) {
      return (Math.random() * (high - low)) + low;
    },
    Time:              ret0f32("Time"),

    // voids (no return)
    SetModel:          noop("SetModel"),
    SetSize:           noop("SetSize"),
    ChangeLevel:       noop("ChangeLevel"),
    GetSpawnParms:     noop("GetSpawnParms"),
    SaveSpawnParms:    noop("SaveSpawnParms"),
    VecToAngles:       noop("VecToAngles"),
    MoveToOrigin:      noop("MoveToOrigin"),
    ChangeYaw:         noop("ChangeYaw"),
    ChangePitch:       noop("ChangePitch"),
    MakeVectors:       noop("MakeVectors"),
    AngleVectors:      noop("AngleVectors"),
    RemoveEntity: function(edict_ptr) {
      console.log('RemoveEntity', edict_ptr);
      var view = resolveEdictView(edict_ptr);
      if (view != null)
      {
        // Free private data
        if (view.pvPrivateData)
        {
          HL_Free(view.pvPrivateData);
          view.pvPrivateData = 0;
        }
        // Free edict
        freeEdict(view);
      }
    },
    MakeStatic:        noop("MakeStatic"),
    SetOrigin:         noop("SetOrigin"),
    EmitSound:         noop("EmitSound"),
    EmitAmbientSound:  noop("EmitAmbientSound"),
    TraceLine:         noop("TraceLine"),
    TraceToss:         noop("TraceToss"),
    TraceSphere:       noop("TraceSphere"),
    GetAimVector:      noop("GetAimVector"),
    ServerCommand:     noop("ServerCommand"),
    ServerExecute:     noop("ServerExecute"),
    //ClientCommand:     noop("ClientCommand"),
    ClientCommandBuffer: function(ent_ptr, buf_ptr) {
      console.log("[ClientCommand] ", ent_ptr, memoryCtx.readCString(buf_ptr));
    },
    ParticleEffect:    noop("ParticleEffect"),
    LightStyle:        noop("LightStyle"),
    MessageBegin:      noop("MessageBegin"),
    MessageEnd:        noop("MessageEnd"),
    WriteByte:         noop("WriteByte"),
    WriteChar:         noop("WriteChar"),
    WriteShort:        noop("WriteShort"),
    WriteLong:         noop("WriteLong"),
    WriteAngle:        noop("WriteAngle"),
    WriteCoord:        noop("WriteCoord"),
    WriteString:       noop("WriteString"),
    WriteEntity:       noop("WriteEntity"),
    CVarRegister: function(cvar_ptr) {
      var view = cvar_t.view(cvar_ptr, memoryCtx);
      cvarMgr.registerCvar(memoryCtx.readCString(view.name), cvar_ptr);
    },
    CVarSetFloat: function(cvar_name, value) {
      cvarMgr.setCvarFloat(memoryCtx.readCString(cvar_name), value);
    },
    CVarSetString: function(cvar_name, value) {
      cvarMgr.setCvar(memoryCtx.readCString(cvar_name), memoryCtx.readCString(value));
    },
    //AlertMessage:      noop("AlertMessage"),
    AlertMessageBuffer:      function(alertType, ptr) {
      const str = memoryCtx.readCString(ptr);
      console.log(`[Engine::AlertMessage] ${alertType} ${str}`);
    },
    //EngineFprintf:     noop("EngineFprintf"),
    FreeEntPrivateData: function(edict_ptr){
        console.log('FreeEntPrivateData', edict_ptr);
        var view = resolveEdictView(edict_ptr);
        // Free private data
        if (view != null && view.pvPrivateData)
        {
          HL_Free(view.pvPrivateData);
          view.pvPrivateData = 0;
        }
    },
    RegUserMsg:        ret0i32("RegUserMsg"), // already above; keep once
    AnimationAutomove: noop("AnimationAutomove"),
    GetBonePosition:   noop("GetBonePosition"),
    //ClientPrintf:      noop("ClientPrintf"),
    ClientPrintf:       function(edict_ptr, print_type, msg_ptr) {
      const msg = memoryCtx.readCString(msg_ptr);
      console.log(`[Engine::ClientPrint] ${msg}`);
    },
    ServerPrint:       function(ptr) {
      const str = memoryCtx.readCString(ptr);
      console.log(`[Engine::ServerPrint] ${str}`);
    },
    GetAttachment:     noop("GetAttachment"),
    CRC32_Init:        noop("CRC32_Init"),
    CRC32_ProcessBuffer: noop("CRC32_ProcessBuffer"),
    CRC32_ProcessByte:   noop("CRC32_ProcessByte"),
    CRC32_Final:       ret0i32("CRC32_Final"), // SDK returns CRC32_t (u32)
    SetView:           noop("SetView"),
    CrosshairAngle:    noop("CrosshairAngle"),
    FreeFile:          noop("FreeFile"),
    EndSection:        noop("EndSection"),
    Cvar_RegisterVariable: noop("Cvar_RegisterVariable"), // older variant?
    FadeClientVolume:  noop("FadeClientVolume"),
    SetClientMaxspeed: noop("SetClientMaxspeed"),
    RunPlayerMove:     noop("RunPlayerMove"),
    InfoKeyValue:      ret0i32("InfoKeyValue"), // already above (int return)
    SetKeyValue:       noop("SetKeyValue"),
    SetClientKeyValue: noop("SetClientKeyValue"),
    StaticDecal:       noop("StaticDecal"),
    BuildSoundMsg:     noop("BuildSoundMsg"),
    GetPlayerStats:    noop("GetPlayerStats"),
    AddServerCommand:  noop("AddServerCommand"),
    Voice_SetClientListening: ret0i32("Voice_SetClientListening"),
    Info_RemoveKey:    noop("Info_RemoveKey"),
    SetPhysicsKeyValue:noop("SetPhysicsKeyValue"),
    PrecacheEvent:     ret0i32("PrecacheEvent"),
    PlaybackEvent:     noop("PlaybackEvent"),
    SetFatPVS:         ret0i32("SetFatPVS"),
    SetFatPAS:         ret0i32("SetFatPAS"),
    CheckVisibility:   ret0i32("CheckVisibility"),
    DeltaSetField:     noop("DeltaSetField"),
    DeltaUnsetField:   noop("DeltaUnsetField"),
    DeltaAddEncoder:   noop("DeltaAddEncoder"),
    DeltaSetFieldByIndex: noop("DeltaSetFieldByIndex"),
    DeltaUnsetFieldByIndex: noop("DeltaUnsetFieldByIndex"),
    SetGroupMask:      noop("SetGroupMask"),
    Cvar_DirectSet:    noop("Cvar_DirectSet"),
    ForceUnmodified:   noop("ForceUnmodified"),
    RegisterTutorMessageShown: noop("RegisterTutorMessageShown"),
    ProcessTutorMessageDecayBuffer: noop("ProcessTutorMessageDecayBuffer"),
    ConstructTutorMessageDecayBuffer: noop("ConstructTutorMessageDecayBuffer"),
    ResetTutorMessageDecayData: noop("ResetTutorMessageDecayData"),
    QueryClientCvarValue:  noop("QueryClientCvarValue"),
    QueryClientCvarValue2: noop("QueryClientCvarValue2"),
    SequenceGet:       ret0i32("SequenceGet"),
    SequencePickSentence: ret0i32("SequencePickSentence"),
  };

  // Instantiate
  const { instance, module } = await WebAssembly.instantiate(wasmBytes, { engine });
  memoryCtx = new MemCtx(instance.exports.memory);

  cvarMgr = new CvarManager(memoryCtx, instance);

  console.log("Loaded server.wasm. Exports:", Object.keys(instance.exports));

  // Call C initializers
  const doConst = instance.exports.__wasm_call_ctors;
  doConst();

  // Grab common functions
  HL_Alloc = instance.exports.HL_Alloc;
  HL_Free = instance.exports.HL_Free;
  spawnThunk = instance.exports.HL_SpawnThunk;
  dumpEdict = instance.exports.DumpEdict;

  // Init globals + string base
  globalOffset = HL_Alloc(globalvars_t.SIZE);
  globalsView = globalvars_t.view(globalOffset, memoryCtx);
  stringBase = HL_Alloc(1);
  globalsView.pStringBase = stringBase;
  memoryCtx._m8[stringBase] = 0;

  // Allocate memory for edicts
  entOffset = HL_Alloc(edict_s.SIZE * EdictLimit);
  entEnd = entOffset + (edict_s.SIZE * EdictLimit);
  const stringTempOffset = HL_Alloc(4096);
  initEdicts();

  // Allocate memory for kvd set
  kvdOffset = HL_Alloc(KeyValueData_s.SIZE);
  kvdView = KeyValueData_s.view(kvdOffset, memoryCtx);
  kvdClassNameBuffer = HL_Alloc(1024);
  kvdNameBuffer = HL_Alloc(1024);
  kvdValueBuffer = HL_Alloc(1024);

  // Init dll
  const loadIt = instance.exports.HL_InitEngineFuncsAndVars;
  loadIt(globalOffset);

  instance.exports.GameDLLInit();

  // Test cvars
  console.log("Registered cvars NOW...", cvarMgr.table);
  instance.exports.HL_TestCVars();
  cvarMgr.setCvar("mp_weaponstay", "2");
  console.log("Registered cvars...", cvarMgr.table);
  instance.exports.HL_TestCVars();

  // Test enum func ptrs
  const enumerate = instance.exports.HL_EnumerateFuncPtrs;
  if (typeof enumerate === "function") {
    console.log("➡️  Calling HL_EnumerateFuncPtrs()...");
    enumerate(); // call directly
    console.log("✅ HL_EnumerateFuncPtrs() returned");
  } else {
    console.warn("⚠️  HL_EnumerateFuncPtrs export not found in module");
  }

  // Test cvars update
  cvarMgr.setCvar("mp_weaponstay", "200");
  instance.exports.HL_TestCVars();

  // Test spawn entity
  // NOTE: should use allocString here but this is just a test
  console.log("Entity start: ", entOffset);
  memoryCtx.writeCString(stringTempOffset, 20, "trigger_gravity");
  var edictPtr = engine.CreateNamedEntity(stringTempOffset - stringBase);
  console.log("Made entity: ", edictPtr);
  // DispatchKeyValue test
  console.log('CALLING DispatchKeyValue');
  instance.exports.DispatchKeyValue(edictPtr, setKVD("trigger_gravity", "globalname", "fred"));
  console.log('kvd=', kvdView.szClassName, 'cbuf=', kvdClassNameBuffer);
  console.log('Spawn Result: ', instance.exports.DispatchSpawn(edictPtr));
  instance.exports.DumpEdict(edictPtr, 0);
  memoryCtx.writeCString(stringTempOffset, 20, "trger_gravity");
  edictPtr = engine.CreateNamedEntity(stringTempOffset - stringBase);
  console.log("Made entity: ", edictPtr);

  console.log('-- Testing triggers --');
  // Make two triggers, make one trigger the other
  function makeAndSpawnEnt(props)
  {
    memoryCtx.writeCString(stringTempOffset, 20, props.classname);
    var edictPtr = engine.CreateNamedEntity(stringTempOffset - stringBase);
    Object.keys(props).forEach(key => {
      if (key != 'classname')
      {
        instance.exports.DispatchKeyValue(edictPtr, setKVD(stringTempOffset, key, props[key]));
      }
    });
    console.log('Spawned', instance.exports.DispatchSpawn(edictPtr));
    return edictPtr;
  }

  var tc = makeAndSpawnEnt({'classname': 'trigger_cdaudio', 'targetname': 'counter', 'health': '5'});
  var tb = makeAndSpawnEnt({'classname': 'fireanddie', 'target': 'counter'});

  instance.exports.DispatchThink(tb); // should print message about playing cd track

  return { instance, module };
}

// Load compiled dll
loadServer("dlls/server.wasm", { log: true }).catch(e => console.error(e));
