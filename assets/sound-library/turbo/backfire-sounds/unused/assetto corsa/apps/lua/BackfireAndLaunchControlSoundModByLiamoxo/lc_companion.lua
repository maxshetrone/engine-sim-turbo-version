-- Global companion: no car-file writes, injected car scripts or native hooks.
local script = {}
local shared = require('liamoxo_shared')
local ffi = require('ffi')
local Control = require('lc_control')
local control = Control.new()
local Input = require('lc_input')
local input = Input.new()
local MAGIC, VERSION, BUILD, SIZE, STATUS_SIZE = 0x4C4C4331, 2, 203, 20480, 2048
local COMMAND = 'AcTools.CSP.Liamoxo.LaunchControl.Command.v2'
local STATUS = 'AcTools.CSP.Liamoxo.LaunchControl.Status.v2'
local BINDING_OFFSET, CAPTURE_OFFSET = 18576, 1152
local keys = {'enabled', 'input', 'rpm', 'category', 'volume', 'interior', 'flames',
  'reverb', 'strength', 'decay', 'reflection_delay', 'tunnel', 'tunnel_intensity'}
local integer = {enabled=true, input=true, rpm=true, category=true, volume=true,
  interior=true, flames=true, reverb=true, strength=true, reflection_delay=true,
  tunnel=true, tunnel_intensity=true}
local bounds = {enabled={0,1}, input={0,7}, rpm={1500,18000}, category={0,1},
  volume={0,500}, interior={0,500}, flames={0,1}, reverb={0,1}, strength={0,100},
  decay={0.2,3}, reflection_delay={5,80}, tunnel={0,1}, tunnel_intensity={0,200}}
local options = {enabled=0, input=0, rpm=4000, category=0, volume=100,
  interior=100, flames=1, reverb=1, strength=0, decay=1, reflection_delay=20,
  tunnel=1, tunnel_intensity=100}
local commandRef, statusRef, ep, sp
local epoch, revision, generation, lastHb, stale = 0, -1, -1, -1, 999
local heartbeat, statusGuard, uiSequence, uiGuard, lastFocus = 0, 0, 0, 0, 0
local name, soundReady, soundData = '', false, {values={}, duration=0, peak=0, step=0}
local message, detail, lastError, errors = 'Waiting for Python app', '', '', 0
local carID, alive, wasLive = '', false, false
local target, rawGas, observedRPM, held, limiter, writtenRPM = 0, 0, 0, false, false, nil
local mappingRetry, audioFailed = 0, false
local invalidSnapshotAge = 0
local inputSource = 'Waiting for binding'
local diagnostic = {inputAvailable=false, physicsAvailable=false, gasReady=false, gasDetail=''}
local bindingKey = ''
local capture = {request=0, cancel=0, ack=0, wanted=false, seen=0, sequence=0,
  guard=0, state=0, waiting=false, binding=nil, message=''}
local clone = ffi.new('uint8_t[?]', SIZE)
local function finite(v) return type(v) == 'number' and v == v and v > -math.huge and v < math.huge end
local function clamp(x, a, b) return math.max(a, math.min(b, x)) end
local function uint(p, o) return tonumber(ffi.cast('uint32_t*', p + o)[0]) end
local function float(p, o) return tonumber(ffi.cast('float*', p + o)[0]) end
local function put(p, o, v) ffi.cast('uint32_t*', p + o)[0] = v end
local function putf(p, o, v) ffi.cast('float*', p + o)[0] = v end
local function text(p, o, size, value)
  ffi.fill(p + o, size, 0)
  value = tostring(value)
  ffi.copy(p + o, value, math.min(#value, size - 1))
end
local function readBinding(p, offset)
  local kind = uint(p, offset)
  if kind == 0 then return nil end
  local b = {kind=kind, button=uint(p, offset+4), slot=uint(p, offset+8),
    direction=uint(p, offset+12),
    device=ffi.string(p+offset+16, 64):match('^[^%z]*') or '',
    name=ffi.string(p+offset+80, 256):match('^[^%z]*') or ''}
  if not Input.valid(b) then error('Invalid launch button binding') end
  b.device = b.device:lower()
  return b
end
local function bindingIdentity(b)
  if not b then return '' end
  return table.concat({b.kind, b.button, b.slot, b.direction, b.device, b.name}, '/')
end
local function writeBinding(p, offset, b)
  ffi.fill(p+offset, 336, 0)
  if not b then return end
  put(p, offset, b.kind); put(p, offset+4, b.button)
  put(p, offset+8, b.slot or 0); put(p, offset+12, b.direction or 0)
  text(p, offset+16, 64, b.device or ''); text(p, offset+80, 256, b.name or '')
end
local function report(errorMessage)
  errors = errors + 1
  if lastError ~= tostring(errorMessage) then
    lastError = tostring(errorMessage)
    ac.log('[Launch Control Sound Mod By Liamoxo] ' .. lastError)
  end
end
local effects = require('lc_effects')(options, report)
local rpmPhysics = require('lc_physics').new(report)

local function releasePhysics()
  -- Disable the worker's command immediately. RPM writes do not leave a
  -- persistent override, throttle value or vehicle flag to restore.
  rpmPhysics:release()
  limiter, writtenRPM = false, nil
end

local function reset(requireRelease, keepSound)
  releasePhysics()
  if not keepSound then effects.stop() end
  control:reset(requireRelease)
  audioFailed = false
end

local function sendCapture(state, b, value, retainSequence)
  capture.state, capture.binding, capture.message = state, b, value
  if not sp then return end
  capture.guard = (capture.guard + 2) % 4294967296
  put(sp, CAPTURE_OFFSET, capture.guard+1)
  if not retainSequence then
    capture.sequence = (capture.sequence+1) % 4294967296
    if capture.sequence == 0 then capture.sequence = 1 end
  end
  put(sp, CAPTURE_OFFSET+4, capture.sequence); put(sp, CAPTURE_OFFSET+8, capture.seen)
  put(sp, CAPTURE_OFFSET+12, state)
  writeBinding(sp, CAPTURE_OFFSET+16, b)
  text(sp, CAPTURE_OFFSET+352, 256, value)
  put(sp, CAPTURE_OFFSET, capture.guard)
end

local function cancelCapture(reason)
  if input.capturing or capture.waiting then
    input:cancelCapture(); capture.waiting = false; reset(true)
    sendCapture(3, nil, reason or 'Assignment cancelled; previous binding kept')
  end
end

local function updateCapture(dt)
  if capture.request ~= capture.seen then
    reset(true); input:cancelCapture(); capture.waiting = false
    capture.seen = capture.request
    if capture.wanted and capture.seen ~= 0 and capture.cancel ~= capture.seen then
      local ok, err = input:startCapture()
      sendCapture(ok and 1 or 5, nil, ok and 'Listening: press a button. Escape or click again to cancel.' or err)
    elseif capture.cancel == capture.seen and capture.seen ~= 0 then
      sendCapture(3, nil, 'Assignment cancelled; previous binding kept')
    end
  end
  if capture.cancel == capture.seen and capture.seen ~= 0 then cancelCapture() end
  if capture.waiting and capture.ack == capture.sequence then
    capture.waiting = false; reset(true)
    sendCapture(2, capture.binding, 'Assignment accepted; release the launch button to arm', true)
  end
  if input.capturing then
    local state, b, value = input:capture(dt)
    if state then
      capture.waiting = state == 2
      reset(true); sendCapture(state, b, value)
    end
  end
end

local function initialise()
  if not ac.readMemoryMappedFile or not ac.writeMemoryMappedFile then
    error('CSP shared-memory API unavailable; use CSP 0.2.11 or newer')
  end
  if not statusRef then
    statusRef = ac.writeMemoryMappedFile(STATUS, STATUS_SIZE)
    sp = ffi.cast('uint8_t*', statusRef)
    ffi.fill(sp, STATUS_SIZE, 0)
    put(sp, 4, VERSION); put(sp, 1000, BUILD); put(sp, 0, MAGIC)
  end
  if not commandRef then
    commandRef = ac.readMemoryMappedFile(COMMAND, SIZE)
    ep = ffi.cast('uint8_t*', commandRef)
  end
end

local function readSnapshot()
  local guard = uint(ep, 8)
  if guard % 2 ~= 0 then return false end
  if uint(ep, 20) == revision then return true end
  ffi.copy(clone, ep, SIZE)
  if uint(ep, 8) ~= guard or uint(clone, 8) ~= guard then return false end
  local nextRevision, nextGeneration = uint(clone, 20), uint(clone, 24)
  if nextRevision == revision then return true end
  local candidate = {}
  for i, key in ipairs(keys) do
    local value = integer[key] and uint(clone, 64 + (i-1)*4) or float(clone, 64 + (i-1)*4)
    local range = bounds[key]
    if not finite(value) or value < range[1] - 1e-5 or value > range[2] + 1e-5 then
      error('Invalid shared preference: ' .. key)
    end
    candidate[key] = clamp(value, range[1], range[2])
  end
  local nextName = ffi.string(clone + 128, 2048):match('^[^%z]*') or ''
  if nextName ~= '' and (nextName:find('[\\/:]') or not nextName:lower():match('%.wav$')) then
    error('Invalid sound filename')
  end
  local nextBinding = readBinding(clone, BINDING_OFFSET)
  local nextBindingKey = bindingIdentity(nextBinding)
  local ready, data = uint(clone, 40) == 1, soundData
  local selectionChanged = nextName ~= name or candidate.category ~= options.category
    or nextGeneration ~= generation
  if ready then
    local count = uint(clone, 2188)
    data = {duration=float(clone, 2176), peak=float(clone, 2180),
      step=float(clone, 2184), values={}}
    if count < 1 or count > 4096 or not finite(data.duration) or data.duration <= 0
      or not finite(data.peak) or data.peak <= 0 or not finite(data.step) or data.step <= 0 then
      error('Invalid WAV analysis snapshot')
    end
    for i = 1, count do
      local value = float(clone, 2192 + (i-1)*4)
      if not finite(value) or value < 0 or value > 1.001 then error('Invalid amplitude envelope') end
      data.values[i] = clamp(value, 0, 1)
    end
  end
  local uiPending = uint(clone, 48) ~= uiSequence
  if not uiPending then
    if candidate.rpm ~= options.rpm then control:cancelAudio(); effects.stop(); audioFailed = false end
    if candidate.reverb ~= options.reverb then control:cancelAudio(); effects.stop(); audioFailed = false end
    for _, key in ipairs(keys) do options[key] = candidate[key] end
    shared.syncFromLaunch(options)
  end
  if nextBindingKey ~= bindingKey then
    reset(true); input:setBinding(nextBinding); bindingKey = nextBindingKey
  end
  capture.request, capture.cancel, capture.ack = uint(clone, 36), uint(clone, 52), uint(clone, 56)
  capture.wanted = uint(clone, 60) == 1
  if selectionChanged or (soundReady and not ready) then
    control:cancelAudio(); effects.stop(); audioFailed = false
  end
  name, soundReady, soundData = nextName, ready, data
  revision, generation = nextRevision, nextGeneration
  local focus = uint(clone, 32)
  if focus ~= lastFocus then
    lastFocus = focus
    ac.setWindowOpen('main', true)
  end
  return true
end

local function publishStatus(caps)
  if not sp then return end
  statusGuard = (statusGuard + 2) % 4294967296
  put(sp, 8, statusGuard + 1)
  heartbeat = (heartbeat + 1) % 4294967296
  put(sp, 12, epoch); put(sp, 16, heartbeat); put(sp, 20, caps or 0)
  put(sp, 24, control.state); putf(sp, 28, rawGas); putf(sp, 32, observedRPM)
  putf(sp, 36, target); putf(sp, 40, control.elapsed)
  put(sp, 44, held and 1 or 0); put(sp, 48, limiter and 1 or 0)
  put(sp, 52, effects.outletCount()); put(sp, 56, errors)
  put(sp, 60, effects.playing() and 1 or 0); put(sp, 64, effects.starts())
  putf(sp, 68, effects.tunnelResponse())
  text(sp, 72, 384, message); text(sp, 456, 384, detail)
  text(sp, 840, 160, inputSource); put(sp, 1000, BUILD)
  put(sp, 8, statusGuard)
end

local function updateInner(dt)
  if not ep or not sp then
    mappingRetry = mappingRetry - math.max(0, dt)
    if mappingRetry <= 0 then
      mappingRetry = 0.5
      local ok, err = pcall(initialise)
      if not ok then message, detail = 'CSP companion unavailable', tostring(err) end
    end
    if not ep or not sp then reset(true); return end
  end
  if uint(ep, 0) ~= MAGIC or uint(ep, 4) ~= VERSION then
    alive = false; reset(true); cancelCapture('Python app disconnected; assignment cancelled')
    message, detail = 'Waiting for Python app', 'Enable the Python app in Content Manager'
    publishStatus(0); return
  end
  if uint(ep, 44) ~= BUILD then
    alive = false; reset(true); cancelCapture('Python / CSP version mismatch')
    message, detail = 'Python / CSP versions do not match', 'Install both app folders from v0.2.3 and refresh cache/lua with AC closed'
    publishStatus(0); return
  end
  local nextEpoch = uint(ep, 12)
  if nextEpoch ~= epoch then
    reset(true)
    epoch, revision, generation, lastHb, stale = nextEpoch, -1, -1, -1, 999
    invalidSnapshotAge = 0
    input:cancelCapture(); capture.waiting = false
    capture.seen, capture.sequence, capture.guard, capture.state = 0, 0, 0, 0
    ffi.fill(sp+CAPTURE_OFFSET, 608, 0)
    uiSequence, uiGuard, lastFocus = uint(ep, 48), 0, uint(ep, 32)
    put(sp, 1024, 0); put(sp, 1028, uiSequence)
  end
  local hb = uint(ep, 16)
  if hb ~= lastHb then stale, lastHb = 0, hb else stale = stale + math.max(0, dt) end
  alive = stale < 0.25 and uint(ep, 28) == 1
  if readSnapshot() then invalidSnapshotAge = 0
  else invalidSnapshotAge = invalidSnapshotAge + math.max(0, dt) end
  alive = alive and invalidSnapshotAge < 0.25
  if not alive then cancelCapture('Python app disconnected; assignment cancelled') end
  local sim, car = ac.getSim(), ac.getCar(0)
  local live = alive and car ~= nil and not sim.isPaused and not sim.isInMainMenu
    and not sim.isReplayActive and not sim.isReplayOnlyMode and not sim.isShowroomMode
    and not car.isAIControlled and car.physicsAvailable ~= false
  if live ~= wasLive then reset(true); wasLive = live end
  local currentID = car and ac.getCarID(0) or ''
  if currentID ~= carID then
    reset(true); input:invalidate(); carID = currentID; effects.resolveOutlets()
  end
  if alive then updateCapture(dt) end
  held, rawGas, observedRPM, target = false, 0, car and tonumber(car.rpm) or 0, 0
  diagnostic.gasReady, diagnostic.gasDetail = false, 'Driver throttle input unavailable from CSP'
  local inputReady, inputDetail
  held, inputReady, inputDetail, inputSource = input:read()
  inputSource = inputSource or 'Input API unavailable'
  local apiReady = physics and physics.allowed and physics.startPhysicsWorker
    and physics.getCarInputControls and ac.connect and ac.StructItem
  local permitted = apiReady and physics.allowed() and not sim.isOnlineRace
  local workerReady, workerDetail = rpmPhysics:ready(dt, live and permitted)
  diagnostic.inputAvailable, diagnostic.physicsAvailable = inputReady == true, permitted == true and workerReady
  local busy = input.capturing or capture.waiting
  local available = live and permitted and workerReady and inputReady and finite(observedRPM) and not busy
  -- Read the driver's pedal regardless of button, enabled state or permission
  -- to WRITE physics. This mod never forces throttle or rewrites these inputs.
  -- car.gas can include other vehicle/controller effects and is not substituted.
  if alive and car and car.physicsAvailable ~= false and physics and physics.getCarInputControls then
    local ok, value = pcall(function()
      local inputs = physics.getCarInputControls()
      return inputs and tonumber(inputs.gas)
    end)
    diagnostic.gasReady = ok and finite(value) and value >= 0 and value <= 1.001
    if diagnostic.gasReady then rawGas, diagnostic.gasDetail = clamp(value, 0, 1), ''
    elseif not ok then diagnostic.gasDetail = 'Driver throttle read failed: '..tostring(value) end
  end
  available = available and diagnostic.gasReady
  if car then
    local minimum, maximum = tonumber(car.rpmMinimum), tonumber(car.rpmLimiter)
    if not minimum or not maximum or not finite(minimum) or not finite(maximum)
      or minimum < 0 or maximum <= math.max(1500, minimum + 300) + 100 then
      available = false
      if inputReady then inputDetail = 'Vehicle does not report usable combustion-engine RPM bounds' end
    else target = clamp(options.rpm, math.max(1500, minimum + 300), maximum - 100) end
  end
  local states = Control.states
  local limitRequested, playRequested = control:gate(dt, options.enabled == 1,
    held, rawGas, observedRPM, target, available, soundReady and not audioFailed)
  if not limitRequested then
    releasePhysics()
    -- A released button is also the explicit retry boundary after a file error.
    if not held then audioFailed = false end
  else
    limiter = true
    writtenRPM = control:holdRPM(observedRPM, rawGas, target)
    rpmPhysics:command(writtenRPM ~= nil, writtenRPM, rawGas)
  end
  -- Normal release, throttle lift and OFF can fade a running loop. Invalid
  -- session/input data and rearm states still tear down audio immediately.
  if control.state == states.UNAVAILABLE or control.state == states.RELEASE then
    effects.stop()
  else
    if control.qualifying and not effects.ready() and not audioFailed then
      local ok, err = pcall(effects.prepare, name, car, soundData)
      if not ok then
        audioFailed = true; effects.stop(); control:cancelAudio(); report('WAV: ' .. tostring(err))
      end
    end
    if playRequested and not audioFailed then
      local ok, err = pcall(effects.start)
      if not ok then
        audioFailed = true; effects.stop(); control:cancelAudio(); report('WAV start: ' .. tostring(err))
      end
    elseif not control.qualifying and effects.ready() and not effects.playing() then effects.stop() end
    if effects.ready() then
      local ok, err = pcall(effects.update, dt, car, playRequested)
      if not ok then
        audioFailed = true; effects.stop(); control:cancelAudio(); report('WAV update: ' .. tostring(err))
      end
    end
  end
  if not available then
    if not alive then message, detail = 'Python app disconnected', 'Limiter and audio released'
    elseif input.capturing then message, detail = 'Assign launch button: listening', capture.message
    elseif capture.waiting then message, detail = 'Saving launch button assignment', capture.message
    elseif not live then message, detail = 'Session inactive', 'Paused, menu, replay or non-player physics'
    elseif not apiReady then message, detail = 'Physics API unavailable', 'Use CSP 0.2.11 or newer'
    elseif sim.isOnlineRace then message, detail = 'Online session unsupported', 'Use an offline physics-enabled session'
    elseif not permitted then message, detail = 'Physics access blocked by CSP', 'Select Launch Control Practice By Liamoxo in Content Manager'
    elseif not workerReady then message, detail = 'Physics RPM control unavailable', workerDetail
    elseif not inputReady then message, detail = 'Launch button unavailable', inputDetail or ''
    elseif not diagnostic.gasReady then message, detail = 'Driver throttle unavailable', diagnostic.gasDetail
    else message, detail = 'Vehicle input unavailable', inputDetail or '' end
  elseif options.enabled ~= 1 then message, detail = 'Launch Control Mod: OFF', ''
  elseif control.state == states.RELEASE then message, detail = 'Release launch button to arm', 'Session or input changed'
  elseif audioFailed then message, detail = 'Limiter active; audio unavailable', lastError
  elseif control.state == states.WAITING then message, detail = 'Ready - hold the launch button', inputSource
  elseif control.state == states.THROTTLE then message, detail = 'Limiter active - throttle below 95%',
    (effects.fadingOut() and 'Audio fading out' or 'Audio stopped') .. '; held-button RPM limit remains active'
  elseif control.state == states.RISING then message, detail = 'Limiter active - waiting for target RPM',
    observedRPM > target and 'Engine above target; drivetrain may be back-driving it' or 'Engine accelerating towards launch RPM'
  elseif control.state == states.LOADING then message, detail = 'Limiter active - waiting for sound',
    name == '' and 'Add a WAV and select it in the Python app' or 'Selected WAV is missing or being analysed'
  elseif control.state == states.DELAY then message, detail = 'At launch RPM - qualifying for 0.1 s', name
  else message, detail = 'Launch control sound playing', effects.details() end
  if available and target > 0 and target ~= options.rpm then
    detail = string.format('Selected %.0f; vehicle-safe target %.0f RPM', options.rpm, target)
  end
  local caps = (permitted and workerReady and 1 or 0) + (inputReady and 2 or 0)
    + (ac.AudioEvent and ac.AudioEvent.fromFile and 4 or 0) + (diagnostic.gasReady and 8 or 0)
  publishStatus(caps)
  if ac.debug then
    ac.debug('Liamoxo Launch: state', message)
    ac.debug('Liamoxo Launch: driver gas', rawGas)
    ac.debug('Liamoxo Launch: physics RPM request', writtenRPM or 'none')
    ac.debug('Liamoxo Launch: physics worker', workerReady and '333 Hz' or workerDetail)
    ac.debug('Liamoxo Launch: physics RPM writes', rpmPhysics.channel and tonumber(rpmPhysics.channel.writeCount) or 0)
    ac.debug('Liamoxo Launch: physics RPM last write', rpmPhysics.channel and tonumber(rpmPhysics.channel.writtenRPM) or 0)
    ac.debug('Liamoxo Launch: observed/target RPM', string.format('%.0f / %.0f', observedRPM, target))
    ac.debug('Liamoxo Launch: physics permission', permitted == true)
  end
end

function script.simUpdate(dt)
  if type(dt) ~= 'number' or not finite(dt) then
    reset(true); cancelCapture('Invalid simulation delta; assignment cancelled')
    control.state = Control.states.UNAVAILABLE
    message, detail = 'Launch control stopped', 'Invalid simulation delta'
    publishStatus(0)
    return
  end
  local ok, err = pcall(updateInner, dt)
  if not ok then
    reset(true); cancelCapture('Runtime error; assignment cancelled')
    control.state = Control.states.ERROR
    message, detail = 'Launch control stopped after an error', tostring(err)
    report(err); publishStatus(0)
  end
end

local function sendOptions()
  if not alive or not sp then return end
  uiGuard = (uiGuard + 2) % 4294967296
  put(sp, 1024, uiGuard + 1)
  for i, key in ipairs(keys) do
    if integer[key] then put(sp, 1040 + (i-1)*4, options[key])
    else putf(sp, 1040 + (i-1)*4, options[key]) end
  end
  uiSequence = (uiSequence + 1) % 4294967296
  put(sp, 1028, uiSequence); put(sp, 1024, uiGuard)
  shared.syncFromLaunch(options)
end

local function slider(key, title, lo, hi, format, step)
  ui.setNextItemWidth(-0.1)
  local value = ui.slider('##' .. key, options[key], lo, hi, title .. ': ' .. format)
  if ui.itemEdited() then
    if step then value = math.floor(value / step + 0.5) * step end
    value = clamp(value, lo, hi)
    if value ~= options[key] then
      if key == 'rpm' then control:cancelAudio(); effects.stop() end
      options[key] = value; sendOptions()
    end
  end
end

local function checkbox(key, title)
  if ui.checkbox(title, options[key] == 1) then
    options[key] = options[key] == 1 and 0 or 1
    if key == 'enabled' and options[key] == 0 then reset(false, true) end
    if key == 'reverb' then control:cancelAudio(); effects.stop() end
    sendOptions()
  end
end

shared.onChange = function(key, value)
  if key == 'reflectionDelay' then key = 'reflection_delay' end
  if key ~= 'reverb' and key ~= 'tunnel' and key ~= 'strength' and key ~= 'decay'
    and key ~= 'reflection_delay' and key ~= 'tunnel_intensity' then return end
  if key == 'reverb' or key == 'tunnel' then value = value and 1 or 0 end
  local range = bounds[key]
  if range then value = clamp(value, range[1], range[2]) end
  if options[key] == value then return end
  if key == 'reverb' then control:cancelAudio(); effects.stop() end
  options[key] = value
  sendOptions()
end

function script.windowMain(dt)
  ui.text('CSP companion v0.2.3')
  ui.textWrapped(message)
  if detail ~= '' then ui.textWrapped(detail) end
  ui.separator()
  if not alive then ui.textWrapped('Enable the unified Python Backfire & Launch Control Sound Mod app.'); return end
  checkbox('enabled', 'Launch Control Mod Enabled')
  ui.text('Launch Control Button')
  ui.text(string.format('Button: %s | Physics: %s',
    not diagnostic.inputAvailable and 'unavailable' or held and 'HELD' or 'released',
    diagnostic.physicsAvailable and 'available' or 'blocked'))
  ui.textWrapped(inputSource)
  ui.textWrapped('Assign any supported device button directly in the Python app. Hold to engage; release to disengage.')
  slider('rpm', 'Launch Control RPM', 1500, 18000, '%.0f RPM', 50)
  ui.text(string.format('Vehicle target: %.0f RPM | Driver throttle: %s', target,
    diagnostic.gasReady and string.format('%.0f%%', rawGas * 100) or 'unavailable'))
  ui.separator()
  ui.textWrapped('Choose the active WAV from the combined sound menu in the Python app.')
  slider('volume', 'Volume', 0, 500, '%.0f%%', 1)
  slider('interior', 'Cockpit Volume', 0, 500, '%.0f%%', 1)
  checkbox('flames', 'Exhaust Flames')
  ui.separator()
  ui.textWrapped('Reverb and tunnel effects are configured in the Global Settings tab.')
  ui.textWrapped('CSP track reverb: ' .. effects.nativeReverbStatus())
  ui.separator()
  ui.text(string.format('Outlets: %d | Loop starts: %d | Errors: %d', effects.outletCount(), effects.starts(), errors))
  ui.text(string.format('Physics RPM control: %s | Writes: %d',
    diagnostic.physicsAvailable and '333 Hz' or 'unavailable',
    rpmPhysics.channel and tonumber(rpmPhysics.channel.writeCount) or 0))
end

if ac.onSessionStart then ac.onSessionStart(function()
  reset(true); cancelCapture('Session changed; assignment cancelled'); input:invalidate()
end) end
if ac.onControlSettingsChanged then
  ac.onControlSettingsChanged(function() reset(true); input:invalidate() end)
end
if ac.onCarJumped then ac.onCarJumped(0, function()
  reset(true); cancelCapture('Car reset; assignment cancelled')
end) end
ac.onRelease(function()
  reset(true); input:cancelCapture(); capture.waiting = false
  rpmPhysics:dispose()
  if sp then put(sp, 0, 0) end
  if ac.disposeMemoryMappedFile then
    if commandRef then pcall(ac.disposeMemoryMappedFile, commandRef) end
    if statusRef then pcall(ac.disposeMemoryMappedFile, statusRef) end
  end
  commandRef, statusRef, ep, sp = nil, nil, nil, nil
end)

return script
