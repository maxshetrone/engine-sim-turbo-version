-- Vehicle ID and flame-picker state for the unified Python Car Presets manager.
-- Never touches audio voices, the backfire scheduler, or launch RPM physics.
local shared = require('liamoxo_shared')
local ffi = require('ffi')
local module = {}
local MAGIC, VERSION, SIZE = 0x4C435031, 1, 256
local COMMAND = 'AcTools.CSP.Liamoxo.CarPresets.Command.v1'
local STATUS = 'AcTools.CSP.Liamoxo.CarPresets.Status.v1'
local commandRef, statusRef, cp, sp
local retry = 0
local heartbeat, sequence, ack, guard, epoch = 0, 0, 0, 0, 0
local lastID, lastReport = '', ''
local fields = {'length', 'size', 'brightness', 'red', 'green', 'blue'}
local range = {length={25,300}, size={25,300}, brightness={0,300},
  red={0,1}, green={0,1}, blue={0,1}}
local function getU(p, offset)
  return tonumber(ffi.cast('uint32_t*', p + offset)[0])
end
local function getF(p, offset)
  return tonumber(ffi.cast('float*', p + offset)[0])
end
local function putU(p, offset, value)
  ffi.cast('uint32_t*', p + offset)[0] = value
end
local function putF(p, offset, value)
  ffi.cast('float*', p + offset)[0] = value
end
local function validFloat(v, lo, hi)
  return v == v and v > -math.huge and v < math.huge and v >= lo and v <= hi
end
local function bounded(v, fallback, lo, hi)
  v = tonumber(v)
  if not v or v ~= v or v == math.huge or v == -math.huge then return fallback end
  return math.max(lo, math.min(hi, v))
end
local function writeFlame(p, offset, flame)
  for i, key in ipairs({'length','size','brightness'}) do
    local r = range[key]
    putF(p, offset+(i-1)*4, bounded(flame[key], 100, r[1], r[2]))
  end
  putU(p, offset+12, flame.customColour == true and 1 or 0)
  for i, key in ipairs({'red','green','blue'}) do
    putF(p, offset+12+i*4, bounded(flame[key], 1, 0, 1))
  end
end
local function readFlame(p, offset)
  local result = {length=getF(p, offset), size=getF(p, offset+4),
    brightness=getF(p, offset+8), customColour=getU(p, offset+12),
    red=getF(p, offset+16), green=getF(p, offset+20), blue=getF(p, offset+24)}
  if result.customColour > 1 then return nil end
  for _, key in ipairs(fields) do
    local r = range[key]
    if not validFloat(result[key], r[1], r[2]) then return nil end
  end
  result.customColour = result.customColour == 1
  return result
end
local function openMaps()
  if cp and sp then return true end
  if not ac.readMemoryMappedFile or not ac.writeMemoryMappedFile then return false end
  local ok, err = pcall(function()
    commandRef = ac.readMemoryMappedFile(COMMAND, SIZE)
    statusRef = ac.writeMemoryMappedFile(STATUS, SIZE)
    cp = ffi.cast('uint8_t*', commandRef)
    sp = ffi.cast('uint8_t*', statusRef)
  end)
  if not ok then
    cp, sp = nil, nil
    if tostring(err) ~= lastReport then
      lastReport = tostring(err)
      ac.log('[Liamoxo Car Presets] Waiting for shared-memory bridge: ' .. lastReport)
    end
    return false
  end
  lastReport = ''
  return true
end
local function publish(carID)
  if not sp then return end
  heartbeat = (heartbeat + 1) % 4294967296
  guard = (guard + 2) % 4294967296
  putU(sp, 8, guard + 1)
  putU(sp, 0, MAGIC)
  putU(sp, 4, VERSION)
  putU(sp, 12, heartbeat)
  putU(sp, 16, ack)
  ffi.fill(sp + 20, 128, 0)
  if type(carID) == 'string' then
    ffi.copy(sp + 20, carID, math.min(#carID, 127))
  end
  writeFlame(sp, 148, shared.flames)
  writeFlame(sp, 180, shared.flameDefaults)
  putU(sp, 212, epoch)
  putU(sp, 8, guard)
end
local function receive(carID)
  if not cp or getU(cp, 0) ~= MAGIC or getU(cp, 4) ~= VERSION then return end
  local currentEpoch = getU(cp, 172)
  if currentEpoch == 0 then return end
  if epoch ~= currentEpoch then
    epoch, sequence, ack = currentEpoch, 0, 0
  end
  local before = getU(cp, 8)
  if before % 2 ~= 0 then return end
  local nextSeq = getU(cp, 12)
  if nextSeq == sequence then return end
  local target = ffi.string(cp + 16, 128):match('^[^%z]*') or ''
  local incoming = readFlame(cp, 144)
  if getU(cp, 8) ~= before or before % 2 ~= 0 then return end
  if not incoming or target ~= carID or target == '' then return end
  -- Mutate the one shared appearance table, not its persistent fallback.
  for _, key in ipairs(fields) do shared.flames[key] = incoming[key] end
  shared.flames.customColour = incoming.customColour
  shared.flameRevision = shared.flameRevision + 1
  sequence, ack = nextSeq, nextSeq
end
function module.update(dt)
  if not cp or not sp then
    retry = retry + math.max(0, dt or 0)
    if retry < 0.25 then return end
    retry = 0
    if not openMaps() then return end
  end
  local car = ac.getCar(0)
  local id = car and (ac.getCarID(0) or '') or ''
  -- Do not let a command for the previous car apply to the new one.
  if id ~= lastID then lastID, sequence, ack = id, 0, 0 end
  receive(id)
  publish(id)
end
ac.onRelease(function()
  if sp then putU(sp, 0, 0) end
  if ac.disposeMemoryMappedFile then
    if commandRef then pcall(ac.disposeMemoryMappedFile, commandRef) end
    if statusRef then pcall(ac.disposeMemoryMappedFile, statusRef) end
  end
  commandRef, statusRef, cp, sp = nil, nil, nil, nil
end)
return module
