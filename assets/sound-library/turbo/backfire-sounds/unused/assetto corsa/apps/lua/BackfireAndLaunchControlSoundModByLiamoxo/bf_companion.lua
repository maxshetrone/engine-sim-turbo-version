-- Standalone companion. Owns audiovisual output, never the event model/physics.
-- Published CSP SDK APIs are checked at runtime; missing features fail visibly.
local script = {}
local shared = require('liamoxo_shared')
local ffi = require('ffi')
local MAGIC, VERSION = 0x4C424631, 1
local HEADER, SLOTS, STRIDE = 128, 32, 512
local SIZE = HEADER + SLOTS * STRIDE
local EVENT_NAME = 'AcTools.CSP.Liamoxo.Backfire.Events.v1'
local CONTROL_NAME = 'AcTools.CSP.Liamoxo.Backfire.Control.v1'
local root = ac.getFolder(ac.FolderID.Root)
local soundDir = root .. '/apps/python/BackfireAndLaunchControlSoundModByLiamoxo/Backfire Sounds/'
local overridePath = root .. '/apps/lua/BackfireAndLaunchControlSoundModByLiamoxo/exhaust_overrides.ini'
local keys = {'enabled', 'flames', 'volume', 'activity', 'min_rpm', 'max_rpm',
  'style', 'density', 'duration', 'interior', 'reverb', 'debug'}
local integer = {enabled=true, flames=true, style=true, reverb=true, debug=true}
ffi.cdef [[
typedef struct {
  uint32_t seq; uint32_t epoch;
  float when; float gain; float intensity; float duration; float peak;
  uint32_t flames; char name[256]; uint8_t padding[224];
} LiamoxoBackfireEventV1;
]]
assert(ffi.sizeof('LiamoxoBackfireEventV1') == STRIDE)

local eventRef, controlRef, ep, cp
local epoch, lastSeq, lastHb, stale = 0, 0, -1, 999
local heartbeat, command, reloadCommand, testCommand = 0, 0, 0, 0
local played, dropped, errors, caps = 0, 0, 0, 0
local voices, bursts, outlets = {}, {}, {}
local emitter, carID, generation
local options = {}
local uiPending = false
local lastError = ''
local initError = ''
local outletSource = 'No reliable exhaust coordinates'
local flameFrame = 'Not checked'
local flameEmitCalls, flameEmitAmount = 0, 0
local showFlameMarkers, markerFrames = false, 0
local markerError = ''
local ready = false
local alive = false
local retryTime = 0
local backendInitialised = false
local diagnosticTime = 0

local function clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end
local function finite(v) return v == v and v > -math.huge and v < math.huge end
local function uread(ptr, offset) return tonumber(ffi.cast('uint32_t*', ptr + offset)[0]) end
local function fread(ptr, offset) return tonumber(ffi.cast('float*', ptr + offset)[0]) end
local function uwrite(ptr, offset, v) ffi.cast('uint32_t*', ptr + offset)[0] = v end
local function fwrite(ptr, offset, v) ffi.cast('float*', ptr + offset)[0] = v end

local function report(message)
  errors = errors + 1
  if lastError ~= tostring(message) then
    lastError = tostring(message)
    ac.log('[Backfire Sound Mod By Liamoxo] ' .. lastError)
  end
end

-- Appearance preferences are independent of the event engine and audio.
local flameSettings = shared.flames
local flameSettingsPersistent = shared.flamePersistent
local flameHexDraft, flameHexError, flamePickerError = nil, '', ''
local lastFlameRevision = shared.flameRevision

local function flameValue(key, fallback, lo, hi)
  local value = tonumber(flameSettings[key])
  return value and finite(value) and clamp(value, lo, hi) or fallback
end

local function customFlameColour()
  return flameSettings.customColour == true
end

local function flameRGB()
  return flameValue('red', 1, 0, 1), flameValue('green', 1, 0, 1),
    flameValue('blue', 1, 0, 1)
end

local function flameHex()
  local r, g, b = flameRGB()
  return string.format('#%02X%02X%02X', math.floor(r * 255 + 0.5),
    math.floor(g * 255 + 0.5), math.floor(b * 255 + 0.5))
end

local function saveFlameColour(r, g, b)
  if type(r) ~= 'number' or type(g) ~= 'number' or type(b) ~= 'number'
    or not finite(r) or not finite(g) or not finite(b) then return false end
  flameSettings.red, flameSettings.green, flameSettings.blue =
    clamp(r, 0, 1), clamp(g, 0, 1), clamp(b, 0, 1)
  flameSettings.customColour = true
  flameHexDraft, flameHexError = flameHex(), ''
  return true
end

local function flameAppearanceSlider(key, label, lo, hi, format)
  local value, changed = ui.slider(label .. '##flame_' .. key,
    flameValue(key, 100, lo, hi), lo, hi, format, true)
  if changed and type(value) == 'number' and finite(value) then
    flameSettings[key] = clamp(value, lo, hi)
  end
end

local function drawFlameControls()
  if lastFlameRevision ~= shared.flameRevision then
    lastFlameRevision = shared.flameRevision
    flameHexDraft, flameHexError = nil, ''
  end
  flameAppearanceSlider('length', 'Flame Length', 25, 300, '%.0f%%')
  flameAppearanceSlider('size', 'Flame Size', 25, 300, '%.0f%%')
  flameAppearanceSlider('brightness', 'Flame Brightness', 0, 300, '%.0f%%')
  ui.textWrapped('100% retains the original length, size and brightness. Changes apply to new particles without moving the exhaust outlets.')
  if ui.checkbox('Custom Flame Colour', customFlameColour()) then
    flameSettings.customColour = not customFlameColour()
  end
  local r, g, b = flameRGB()
  local colour = rgbm(r, g, b, 1)
  local pickerAvailable = false
  if ui.colorPicker then
    local flags = ui.ColorPickerFlags or {}
    local pickerFlags = (flags.NoAlpha or 0x2) + (flags.DisplayRGB or 0x100000)
      + (flags.UInt8 or 0x800000) + (flags.PickerHueBar or 0x2000000)
    -- Published signature mutates the colour in place and returns one bool.
    local ok, changed = pcall(ui.colorPicker, 'Flame Colour##flame_colour', colour, pickerFlags)
    if ok then
      pickerAvailable, flamePickerError = true, ''
      if changed then saveFlameColour(colour.r, colour.g, colour.b) end
    else flamePickerError = tostring(changed) end
  else flamePickerError = 'Spectrum picker unavailable on this CSP build' end
  if not pickerAvailable then
    ui.textWrapped('Spectrum picker unavailable; RGB and HEX controls remain available.')
    local channels = {{'red', 'Red'}, {'green', 'Green'}, {'blue', 'Blue'}}
    for _, channel in ipairs(channels) do
      local key = channel[1]
      local value, changed = ui.slider(channel[2] .. '##flame_' .. key,
        math.floor(flameValue(key, 1, 0, 1) * 255 + 0.5), 0, 255, '%.0f', true)
      if changed and type(value) == 'number' and finite(value) then
        local cr, cg, cb = flameRGB()
        if key == 'red' then cr = clamp(value, 0, 255) / 255
        elseif key == 'green' then cg = clamp(value, 0, 255) / 255
        else cb = clamp(value, 0, 255) / 255 end
        saveFlameColour(cr, cg, cb)
      end
    end
  end
  if flameHexDraft == nil then flameHexDraft = flameHex() end
  if ui.inputText then
    local value, changed = ui.inputText('HEX##flame_hex', flameHexDraft)
    if changed and type(value) == 'string' then
      flameHexDraft = value
      local hex = value:match('^%s*#?(%x%x%x%x%x%x)%s*$')
      if hex then
        saveFlameColour(tonumber(hex:sub(1, 2), 16) / 255,
          tonumber(hex:sub(3, 4), 16) / 255, tonumber(hex:sub(5, 6), 16) / 255)
      else flameHexError = 'Enter six HEX digits, for example #59F7FF. Colour is unchanged until valid.' end
    end
  else ui.text('HEX: ' .. flameHex()) end
  if flameHexError ~= '' then ui.textWrapped(flameHexError) end
  ui.textWrapped('Picking a colour enables the custom tint. Disable Custom Flame Colour for the original natural flame shading. CSP temperature shading and exposure affect the final appearance.')
  if not flameSettingsPersistent then ui.textWrapped('No persistent legacy flame defaults found. Save a Car Preset to retain car-specific flame preferences.') end
  if ui.button('Reset Flame Appearance') then
    flameSettings.length, flameSettings.size, flameSettings.brightness = 100, 100, 100
    flameSettings.customColour = false
    flameSettings.red, flameSettings.green, flameSettings.blue = 1, 1, 1
    flameHexDraft, flameHexError = '#FFFFFF', ''
  end
end

-- Optional insert reverb. Keep settings local to this CSP app so the existing
-- Python settings and shared-memory protocol remain unchanged.
local reverbSettings = shared.reverb
local reverbSettingsPersistent = true -- controlled and saved by the unified Python app
local reverbGroup
local nativeReverbGroup
local reverbHasEcho = false
local reverbMeterStatus = 'Not sampled'
local reverbApplied = ''
local reverbError = ''
local reverbFailed = false
local positionReverbGroup
local reverbPosition
local tunnelSettings = shared.tunnel
local tunnelSettingsPersistent = true -- controlled and saved by the unified Python app
local enclosure = {response=0, target=0, timer=0, status='Not sampled', error='',
  roofHits=0, wallHits=0, samples=0, probes={}}
local showTunnelProbes, tunnelProbeDrawError = false, ''

local function tunnelEnabled()
  return type(tunnelSettings.enabled) ~= 'boolean' or tunnelSettings.enabled
end

local function tunnelIntensity()
  local value = tonumber(tunnelSettings.intensity)
  -- Older installations have no intensity preference: retain v0.1.8 exactly.
  return value and finite(value) and clamp(value, 0, 200) or 100
end

local function resetEnclosure()
  enclosure.response, enclosure.target, enclosure.timer = 0, 0, 0
  enclosure.roofHits, enclosure.wallHits, enclosure.probes = 0, 0, {}
  enclosure.status = 'Not sampled'
end

local function enclosureRay(position, direction, length)
  local ray = render.createRay(position, direction, length)
  -- Track geometry only, not the player's roof or nearby cars. Disable
  -- backface culling so tunnel interiors work with single-sided meshes.
  local distance = tonumber(ray:track(-1))
  if not distance or not finite(distance) then error('Invalid track ray distance') end
  -- Explicitly check length too: older CSP builds ignored ray.length here.
  local hit = distance >= 0.25 and distance <= length
  enclosure.probes[#enclosure.probes + 1] = {position=position:clone(),
    finish=position + direction * (hit and distance or length), hit=hit}
  return hit
end

local function sampleEnclosure(car)
  if not render or not render.createRay then error('CSP track raycasting unavailable') end
  enclosure.probes, enclosure.roofHits, enclosure.wallHits = {}, 0, 0
  local origin = car.position + vec3(0, 1.2, 0)
  local forward = vec3(car.look.x, 0, car.look.z)
  if forward:length() < 0.001 then error('Invalid car direction for tunnel detection') end
  forward:normalize()
  local side, up = vec3(forward.z, 0, -forward.x), vec3(0, 1, 0)
  if not enclosureRay(origin, up, 20) then return 0, 'Open: no nearby ceiling' end
  enclosure.roofHits = 1
  for _, offset in ipairs({-6, 6}) do
    if enclosureRay(origin + forward * offset, up, 20) then
      enclosure.roofHits = enclosure.roofHits + 1
    end
  end
  if enclosure.roofHits < 3 then return 0, 'Partial cover: no sustained ceiling' end
  local function sideHit(direction)
    if enclosureRay(origin, direction, 40) then return true end
    -- Retry only missed sides: higher and angled probes can reach curved,
    -- raised or segmented wall geometry that a single horizontal ray misses.
    local raised = origin + up * 1.0
    if enclosureRay(raised, direction, 40) then return true end
    for _, offset in ipairs({-0.6, 0.6}) do
      local angled = (direction + forward * offset):normalize()
      if enclosureRay(raised, angled, 40) then return true end
    end
    return false
  end
  if sideHit(side) then enclosure.wallHits = enclosure.wallHits + 1 end
  if sideHit(side * -1) then enclosure.wallHits = enclosure.wallHits + 1 end
  if enclosure.wallHits == 2 then return 1, 'Enclosed: ceiling and both sides detected' end
  -- A missing wall intersection must not veto a sustained roof and the other
  -- wall. This is the 3/3-ceiling, 1/2-side case in the user's SRP screenshot.
  -- Use slightly reduced response for partial geometry, not invented hits.
  if enclosure.wallHits == 1 then
    return 0.85, 'Enclosed: sustained ceiling and one side (partial wall geometry)'
  end
  return 0, 'Covered: no side geometry detected' 
end

local function updateEnclosure(dt, car)
  local strength = tonumber(reverbSettings.strength)
  if not tunnelEnabled() or options.reverb ~= 1 or not strength or not finite(strength) or strength <= 0 then
    resetEnclosure()
    enclosure.status = not tunnelEnabled() and 'Automatic response disabled'
      or 'Extra reverb off'
    return
  end
  enclosure.timer = enclosure.timer - dt
  if enclosure.error == '' and enclosure.timer <= 0 then
    enclosure.timer = 0.15
    local ok, target, status = pcall(sampleEnclosure, car)
    enclosure.samples = enclosure.samples + 1
    if ok then
      enclosure.target, enclosure.status = target, status
    else
      -- Geometry failures never mark the audio backend failed or interrupt a
      -- sample. Fade back to the user's unchanged outdoor DSP values.
      enclosure.target, enclosure.status, enclosure.error = 0, 'Detector unavailable', tostring(target)
      enclosure.probes = {}
    end
  end
  local tau = enclosure.target > enclosure.response and 0.25 or 0.8
  enclosure.response = enclosure.response + (enclosure.target - enclosure.response)
    * (1 - math.exp(-dt / tau))
  if enclosure.response < 0.0001 then enclosure.response = 0
  elseif enclosure.response > 0.9999 then enclosure.response = 1 end
end

local nativeTrackReverb = 'Unknown: CSP setting unavailable'
do
  -- Read merged CSP settings only. Never change global audio or track files.
  local ok, force = pcall(function()
    if not ac.INIConfig or not ac.INIConfig.cspModule or not ac.CSPModuleID
      or not ac.CSPModuleID.General then return nil end
    return ac.INIConfig.cspModule(ac.CSPModuleID.General):get('AUDIO', 'FORCE_REVERB', -2)
  end)
  if ok then
    if force == -1 then nativeTrackReverb = 'Default: track-controlled'
    elseif force == 0 then nativeTrackReverb = 'Disabled by CSP (FORCE_REVERB=0)'
    elseif force == 1 then nativeTrackReverb = 'Forced on by CSP (FORCE_REVERB=1)' end
  end
end

local function reverbValue(key, fallback, lo, hi)
  local value = tonumber(reverbSettings[key])
  if not value or not finite(value) then return fallback end
  return clamp(value, lo, hi)
end

local function reverbControls()
  return reverbValue('strength', 0, 0, 100),
    reverbValue('decay', 1.0, 0.2, 3.0),
    reverbValue('reflectionDelay', 20, 5, 80)
end

local function effectiveReverb()
  local strength, decay, delay = reverbControls()
  local response = tunnelEnabled() and options.reverb == 1 and strength > 0
    and math.floor(enclosure.response * 100 + 0.5) / 100 or 0
  if options.reverb ~= 1 then strength = 0 end
  local intensity = tunnelIntensity() / 100
  local scaledResponse = response * intensity
  -- The proven 100% preset remains the baseline. Above it, distinct native
  -- Echo DSP reflections supply extra presence even if the reverb is capped.
  local extra = response * clamp(intensity - 1, 0, 1)
  local echoGain = 0.65 * strength / 100 * extra
  local feedback = extra > 0 and 30 + 25 * extra or 0
  return strength * (1 + 2 * scaledResponse),
    math.min(6, decay * (1 + 1.5 * scaledResponse)),
    delay + 25 * scaledResponse, math.min(100, 35 + 85 * scaledResponse),
    echoGain, feedback
end

local function reverbSignature(strength, decay, delay, lateDelay, echoGain, feedback)
  return string.format('%.6f/%.6f/%.6f/%.6f/%.6f/%.6f',
    strength, decay, delay, lateDelay, echoGain, feedback)
end

local function forgetReverbGroup()
  -- Called only AFTER original voices have been cleared on session resets.
  if reverbGroup then pcall(function() reverbGroup:dispose() end) end
  if nativeReverbGroup then pcall(function() nativeReverbGroup:dispose() end) end
  reverbGroup, nativeReverbGroup, reverbHasEcho = nil, nil, false
  reverbApplied, reverbFailed, reverbPosition, reverbMeterStatus = '', false, nil, 'Not sampled'
  resetEnclosure()
end

local function configureReverb(group, strength, decay, delay, lateDelay, echoGain, feedback)
  -- DSP 0 is always the manual SFX reverb. This group has native response
  -- disabled, so native environmental processing belongs to a different host.
  local wet = strength > 0 and clamp(20 * math.log(0.3 * strength / 100) / math.log(10), -80, 0) or -80
  group:setDSPParameter(0, 0, decay * 1000)
  group:setDSPParameter(0, 1, delay)
  group:setDSPParameter(0, 2, clamp(lateDelay, 0, 100))
  group:setDSPParameter(0, 11, wet)
  group:setDSPParameter(0, 12, 0)
  if reverbHasEcho then
    -- Echo delay is initialized once: changing it would reset its buffer.
    -- Dry stays at unity. Wet is silent at <=100%, outside enclosures or
    -- when either reverb toggle/base strength is off. Feedback never reaches
    -- self-sustaining values, and the existing limiter follows both effects.
    local echoWet = echoGain > 0 and clamp(20 * math.log(echoGain) / math.log(10), -80, 0) or -80
    group:setDSPParameter(1, 1, feedback)
    group:setDSPParameter(1, 2, 0)
    group:setDSPParameter(1, 3, echoWet)
  end
end

local function updateReverbGroup()
  if not reverbGroup then return end
  local strength, decay, delay, lateDelay, echoGain, feedback = effectiveReverb()
  -- Mute the processed tail as well when the normal volume control is zero.
  -- Parent group otherwise has no additional spatial or camera attenuation.
  local ok, err = pcall(function()
    reverbGroup.volume = options.volume and options.volume <= 0 and 0 or 1
    if nativeReverbGroup then nativeReverbGroup.volume = reverbGroup.volume end
    if reverbFailed then return end
    -- Track the source even between backfires, while the group renders tails.
    local car = ac.getCar(0)
    if car then
      positionReverbGroup(reverbGroup, car)
      if nativeReverbGroup then positionReverbGroup(nativeReverbGroup, car) end
    end
    local signature = reverbSignature(strength, decay, delay, lateDelay, echoGain, feedback)
    if signature ~= reverbApplied then
      configureReverb(reverbGroup, strength, decay, delay, lateDelay, echoGain, feedback)
      reverbApplied = signature
    end
  end)
  if not ok then
    -- Do not dispose the group: playing original voices are its children.
    -- New voices fall back to the original path; existing children finish.
    reverbError, reverbFailed = tostring(err), true
  end
end

local function acquireReverbGroup(car)
  local strength, decay, delay, lateDelay, echoGain, feedback = effectiveReverb()
  if options.reverb ~= 1 or strength <= 0 or reverbFailed then return nil end
  if reverbGroup then return reverbGroup end
  local created, nativeCreated
  local ok, err = pcall(function()
    if not ac.AudioEvent.group or not ac.AudioDSP or not ac.AudioDSP.SFXReverb
      or not ac.AudioDSP.Limiter then error('Additional reverb DSP APIs unavailable on this CSP build') end
    -- Retain one native environmental request, on a separate parent with
    -- no manual DSP. Original WAVs still receive 3D attenuation only once.
    nativeCreated = ac.AudioEvent.group({use3D=false, dsp={}}, true)
    if not nativeCreated or not nativeCreated:isValid() then
      error('Could not create the native environmental parent')
    end
    nativeCreated.volume = options.volume and options.volume <= 0 and 0 or 1
    nativeCreated.cameraInteriorMultiplier = 1
    nativeCreated.cameraExteriorMultiplier = 1
    nativeCreated.cameraTrackMultiplier = 1
    positionReverbGroup(nativeCreated, car)
    nativeCreated:start()
    reverbHasEcho = ac.AudioDSP.Echo ~= nil
    local effects = reverbHasEcho
      and {ac.AudioDSP.SFXReverb, ac.AudioDSP.Echo, ac.AudioDSP.Limiter}
      or {ac.AudioDSP.SFXReverb, ac.AudioDSP.Limiter}
    created = ac.AudioEvent.group({use3D=false, group=nativeCreated, dsp=effects}, false)
    if not created or not created:isValid() or not created.setDSPParameter then
      error('Could not create the additional reverb group')
    end
    created.volume = options.volume and options.volume <= 0 and 0 or 1
    created.cameraInteriorMultiplier = 1
    created.cameraExteriorMultiplier = 1
    created.cameraTrackMultiplier = 1
    -- Configure the unit before it receives sound, including a muted wet level
    -- while applying parameters. No WAV padding, copies or scheduled echoes.
    created:setDSPParameter(0, 11, -80)
    created:setDSPParameter(0, 3, 5000)    -- HF reference, Hz
    created:setDSPParameter(0, 4, 50)      -- faster HF decay, percent
    created:setDSPParameter(0, 5, 90)      -- diffusion, percent
    created:setDSPParameter(0, 6, 90)      -- density, percent
    created:setDSPParameter(0, 7, 250)     -- low shelf reference, Hz
    created:setDSPParameter(0, 8, -3)      -- keep the added tail from getting boomy
    created:setDSPParameter(0, 9, 6500)    -- soften the added tail, Hz
    created:setDSPParameter(0, 10, 50)     -- early/late mix, percent
    -- Post-reverb limiter, no maximizer boost. Only the opt-in processed mix
    -- uses it; strength=0 from startup takes the exact previous audio path.
    if reverbHasEcho then
      created:setDSPParameter(1, 3, -80) -- mute echoes before receiving audio
      created:setDSPParameter(1, 0, 165) -- fixed reflection spacing, ms
      created:setDSPParameter(1, 1, 0)
      created:setDSPParameter(1, 2, 0)
    end
    local limiterIndex = reverbHasEcho and 2 or 1
    created:setDSPParameter(limiterIndex, 0, 80)      -- release, ms
    created:setDSPParameter(limiterIndex, 1, -0.5)    -- output ceiling, dB
    created:setDSPParameter(limiterIndex, 2, 0)       -- no amplification
    configureReverb(created, strength, decay, delay, lateDelay, echoGain, feedback)
    positionReverbGroup(created, car)
    created:start()
    reverbGroup, nativeReverbGroup, reverbApplied, reverbError = created, nativeCreated,
      reverbSignature(strength, decay, delay, lateDelay, echoGain, feedback), ''
  end)
  if not ok then
    -- Nothing is routed here yet, so disposing a failed new group is safe.
    if created then pcall(function() created:dispose() end) end
    if nativeCreated then pcall(function() nativeCreated:dispose() end) end
    reverbHasEcho = false
    reverbError, reverbFailed = tostring(err), true
    return nil
  end
  return reverbGroup
end

local function loadBackfireAudio(filename, car)
  local params = {filename=soundDir .. filename,
    use3D=true, useOcclusion=true, loop=false, minDistance=2, maxDistance=180,
    dopplerEffect=1}
  local group = acquireReverbGroup(car)
  if group then
    params.group = group
    -- One environmental request per route. The separate native parent owns it
    -- for grouped voices; direct/fallback voices retain the original request.
    local ok, audio = pcall(ac.AudioEvent.fromFile, params, false)
    if ok and audio and audio:isValid() then return audio end
    if ok and audio then pcall(function() audio:dispose() end) end
    reverbError = ok and 'Grouped WAV did not load; original playback used' or tostring(audio)
    reverbFailed = true
    params.group = nil
  end
  -- This is exactly the original file creation configuration.
  return ac.AudioEvent.fromFile(params, options.reverb == 1)
end

local function extraReverbSlider(key, label, lo, hi, format, integerMode)
  local strength, decay, delay = reverbControls()
  local values = {strength=strength, decay=decay, reflectionDelay=delay}
  local value, changed = ui.slider(label .. '##extra_reverb_' .. key,
    values[key], lo, hi, format, integerMode)
  if changed and finite(value) then
    reverbSettings[key] = clamp(value, lo, hi)
    shared.change(key, reverbSettings[key])
    updateReverbGroup()
  end
end

local function tunnelIntensitySlider()
  local value, changed = ui.slider('Tunnel Reverb Intensity##tunnel_reverb_intensity',
    tunnelIntensity(), 0, 200, '%.0f%%', true)
  if changed and finite(value) then
    tunnelSettings.intensity = clamp(value, 0, 200)
    shared.change('tunnel_intensity', tunnelSettings.intensity)
    -- Update the existing DSP without resetting detection or playing voices.
    updateReverbGroup()
  end
end

local function clearOutput()
  for i = #voices, 1, -1 do
    pcall(function() voices[i].audio:dispose() end)
    voices[i] = nil
  end
  bursts = {}
  forgetReverbGroup()
end

local function readOptions()
  for i, key in ipairs(keys) do
    local off = 20 + (i - 1) * 4
    options[key] = integer[key] and uread(ep, off) or fread(ep, off)
  end
end

local function sendOptions()
  if not ep or not cp or not alive then return end
  local guard = uread(cp, 44)
  if guard % 2 ~= 0 then guard = guard + 1 end
  uwrite(cp, 44, guard + 1)
  for i, key in ipairs(keys) do
    local off = 48 + (i - 1) * 4
    if integer[key] then uwrite(cp, off, options[key]) else fwrite(cp, off, options[key]) end
  end
  uwrite(cp, 96, reloadCommand)
  uwrite(cp, 100, testCommand)
  command = command + 1
  uwrite(cp, 40, command)
  uwrite(cp, 44, guard + 2)
  uiPending = true
end

local function validVector(v)
  return v and finite(v.x) and finite(v.y) and finite(v.z)
end

local function readVector(config, section, key)
  -- The typed INI getter converts malformed/missing components to zero.
  -- Read original components instead: every axis must actually be present.
  local raw = config:get(section, key, nil)
  if type(raw) ~= 'table' or #raw ~= 3 then return nil end
  local x, y, z = tonumber(raw[1]), tonumber(raw[2]), tonumber(raw[3])
  if not x or not y or not z or not finite(x) or not finite(y) or not finite(z) then return nil end
  return vec3(x, y, z)
end

local function collectDefinitions(config, prefix)
  local result = {}
  if not config or not config.sections then return result end
  -- Iterate actual sections, including gaps and multiple exhaust outlets.
  local names = {}
  local literalPrefix = prefix:gsub('([^%w])', '%%%1')
  for name in pairs(config.sections) do
    if name:match('^' .. literalPrefix .. '%d+$') then names[#names + 1] = name end
  end
  table.sort(names)
  for _, name in ipairs(names) do
    local p = readVector(config, name, 'POSITION')
    local d = readVector(config, name, 'DIRECTION')
    if validVector(p) and validVector(d) and p:length() < 20 and d:length() > 0.001 then
      local startSize = config:get(name, 'VSIZE_START', 0.06)
      local endSize = config:get(name, 'VSIZE_END', 0.10)
      local multiplier = config:get(name, 'SIZE_MULT', 1)
      if not finite(startSize) then startSize = 0.06 end
      if not finite(endSize) then endSize = 0.10 end
      if not finite(multiplier) then multiplier = 1 end
      result[#result + 1] = {position=p, direction=d:clone():normalize(), section=name,
        size=clamp(math.max(startSize, endSize), 0.04, 0.16),
        sizeMultiplier=clamp(multiplier, 0.1, 2)}
    end
  end
  return result
end

local function resolveOutlets()
  outlets = {}
  outletSource = 'No reliable exhaust coordinates'
  if not ac.INIConfig or not ac.INIConfig.carData then return end
  -- An absent/broken optional override must not block automatic car data.
  if ac.INIConfig.load then
    local ok, specified = pcall(function()
      return collectDefinitions(ac.INIConfig.load(overridePath), carID .. '_FLAME_')
    end)
    if ok and #specified > 0 then
      outlets, outletSource = specified, 'App exhaust override'
      return
    end
  end
  local ok, found = pcall(function()
    local carData = ac.INIConfig.carData(0, 'flames.ini')
    local definitions = collectDefinitions(carData, 'FLAME_')
    if #definitions > 0 then outletSource = 'Car flames.ini (read only)' end
    return definitions
  end)
  if ok then outlets = found else report('Exhaust lookup: ' .. tostring(found)) end
end

local function worldPoint(car, p) return car.transform:transformPoint(p) end
local function worldDirection(car, d) return car.transform:transformVector(d):normalize() end

local function flameTransform(car)
  -- Match the model-local flame markers to the graphics/body frame.
  -- bodyTransform is the graphics/model-to-world frame used by CSP tools.
  local ok, transform = pcall(function() return car.bodyTransform end)
  if ok and transform then
    flameFrame = 'Model bodyTransform'
    return transform
  end
  flameFrame = 'Unavailable: flames suppressed'
  return nil
end

local function placeVoice(voice, car)
  local p, d
  if #outlets > 0 then
    -- One source per sound avoids multiplying loudness on dual exhausts.
    p, d = worldPoint(car, outlets[1].position), worldDirection(car, outlets[1].direction)
  else
    p, d = car.position, car.look
  end
  voice.audio:setPosition(p, d, car.up, car.velocity)
end

positionReverbGroup = function(group, car)
  local p, d = car.position, car.look
  if #outlets > 0 then
    p, d = worldPoint(car, outlets[1].position), worldDirection(car, outlets[1].direction)
  end
  group:setPosition(p, d, car.up, car.velocity)
  reverbPosition = p:clone()
end

local function emitParticle(burst, car, amount)
  if not emitter then return end
  local transform = flameTransform(car)
  if not transform then return end
  local brightness = 1.6 * flameValue('brightness', 100, 0, 300) / 100
  if customFlameColour() then
    local r, g, b = flameRGB()
    emitter.color = rgbm(r, g, b, brightness)
    -- A hotter base exposes all tint channels. CSP still owns the shading;
    -- the selected RGB is a multiplier, not a replacement shader colour.
    emitter.temperatureMultiplier = 3.0
  else
    emitter.color = rgbm(1, 1, 1, brightness)
    emitter.temperatureMultiplier = 1
  end
  emitter.flameIntensity = 1.1 + 1.3 * burst.strength
  for _, outlet in ipairs(outlets) do
    emitter.size = clamp(outlet.size * outlet.sizeMultiplier * (0.9 + 0.35 * burst.strength), 0.035, 0.18)
      * flameValue('size', 100, 25, 300) / 100
    local pos = transform:transformPoint(outlet.position)
    local dir = transform:transformVector(outlet.direction)
    if not validVector(pos) or not validVector(dir) or dir:length() <= 0.001 then
      error('Invalid model-to-world flame transform')
    end
    dir = dir:normalize()
    local jetSpeed = (1.4 + 2.0 * burst.strength) * flameValue('length', 100, 25, 300) / 100
    local velocity = car.velocity + dir * jetSpeed
    emitter:emit(pos, velocity, amount)
    flameEmitCalls = flameEmitCalls + 1
    flameEmitAmount = flameEmitAmount + amount
    outlet.lastEmitPosition, outlet.lastEmitVelocity = pos:clone(), velocity:clone()
  end
end

local function emitFlamesSafely(burst, car, amount)
  local ok, err = pcall(emitParticle, burst, car, amount)
  if not ok then
    report('Flame emitter disabled: ' .. tostring(err))
    emitter, bursts = nil, {}
    caps = caps - (caps % 4 >= 2 and 2 or 0)
  end
end

-- Preserve each WAV's own amplitude and the user-selected dry gain.
-- Do not scale one shot down because a louder WAV or another voice is playing.
-- Spatial audio, cockpit attenuation and environmental reverb remain separate.
local function rebalanceVoiceGains()
  for _, voice in ipairs(voices) do
    voice.gain = voice.requested
    voice.peakContribution = voice.gain * voice.peak
    if voice.audio:isValid() then
      voice.audio.volume = options.volume <= 0 and 0 or voice.gain
    end
  end
end

local function startEvent(e, car)
  local filename = ffi.string(e.name, 256):match('^[^%z]+') or ''
  if not filename:lower():match('^backfire_%d+%.wav$') then
    report('Rejected event filename')
    dropped = dropped + 1
    return
  end
  if not (finite(e.gain) and finite(e.intensity) and finite(e.duration) and finite(e.peak))
    or e.gain < 0 or e.gain > 5.01 or e.intensity < 0 or e.intensity > 1
    or e.duration <= 0 or e.peak <= 0 or e.peak > 1 then
    report('Rejected invalid event metadata')
    dropped = dropped + 1
    return
  end
  if #voices >= 4 then dropped = dropped + 1 return end
  local audio, voice
  local ok, err = pcall(function()
    audio = loadBackfireAudio(filename, car)
    if not audio or not audio:isValid() then error('Could not load WAV: ' .. filename) end
    audio.cameraInteriorMultiplier = clamp(options.interior / 100, 0, 5)
    audio.cameraExteriorMultiplier = 1
    audio.cameraTrackMultiplier = 1
    voice = {audio=audio, age=0, duration=tonumber(e.duration),
      peak=tonumber(e.peak), peakContribution=0, gain=0,
      requested=tonumber(e.gain)}
    placeVoice(voice, car)
    voices[#voices + 1] = voice
    -- Set each voice's requested gain BEFORE this event starts, so its
    -- initial transient is not deliberately muted.
    rebalanceVoiceGains()
    audio:start()
  end)
  if not ok then
    if voice then
      for i = #voices, 1, -1 do
        if voices[i] == voice then table.remove(voices, i) break end
      end
      -- Restore the existing voices after a failed start.
      pcall(rebalanceVoiceGains)
    end
    if audio then pcall(function() audio:dispose() end) end
    report(err)
    dropped = dropped + 1
    return
  end
  played = played + 1
  if e.flames == 1 and options.flames == 1 and #outlets > 0 and emitter then
    -- At most one burst envelope; close pops refresh it, never stack forever.
    local strength = tonumber(e.intensity)
    local b = {strength=strength, remaining=0.025 + 0.065 * strength, accumulator=0}
    bursts[1] = b
    emitFlamesSafely(b, car, 2.0 + 3.0 * strength)
  end
end

local function initialise()
  if not ac.readMemoryMappedFile or not ac.writeMemoryMappedFile then
    initError = 'CSP memory-mapping API unavailable. Update CSP.'
    return
  end
  local ok, err = pcall(function()
    if not controlRef then
      controlRef = ac.writeMemoryMappedFile(CONTROL_NAME, HEADER)
      cp = ffi.cast('uint8_t*', controlRef)
      ffi.fill(cp, HEADER, 0)
      uwrite(cp, 0, MAGIC)
      uwrite(cp, 4, VERSION)
    end
    if not eventRef then
      eventRef = ac.readMemoryMappedFile(EVENT_NAME, SIZE)
      ep = ffi.cast('uint8_t*', eventRef)
    end
    if backendInitialised then return end
    if ac.AudioEvent and ac.AudioEvent.fromFile then caps = caps + 1 end
    if ac.Particles and ac.Particles.Flame then
      local success, result = pcall(ac.Particles.Flame,
        {color=rgbm(1, 1, 1, 1.6), size=0.10, temperatureMultiplier=1,
          flameIntensity=1.1, carIndex=0})
      if success then emitter = result caps = caps + 2 else report(result) end
    end
    if ac.INIConfig and ac.INIConfig.carData then caps = caps + 4 end
    ready = caps % 2 == 1
    backendInitialised = true
    if not ready then initError = 'CSP custom WAV audio API unavailable. Update CSP.' end
  end)
  -- Python and Lua apps can initialise in either order. Retry mapping quietly.
  if not ok then initError = 'Waiting for Python engine: ' .. tostring(err)
  elseif ready then initError = '' end
end

initialise()

-- Visible in Lua Debug even if the app window has not been registered/opened.
-- Do not make diagnostics depend on the Python debug toggle: the bridge can
-- fail before that setting becomes available.
local function publishDiagnostics()
  if not ac.debug then return end
  ac.debug('Liamoxo: companion version', '0.1.12-flame-customisation')
  if ac.getPatchVersionCode then
    ac.debug('Liamoxo: CSP version code', ac.getPatchVersionCode())
  end
  ac.debug('Liamoxo: initialisation', initError ~= '' and initError or 'Ready')
  ac.debug('Liamoxo: last output error', lastError ~= '' and lastError or 'None')
  ac.debug('Liamoxo: event mapping open', ep ~= nil)
  ac.debug('Liamoxo: control mapping open', cp ~= nil)
  ac.debug('Liamoxo: audio backend ready', ready)
  ac.debug('Liamoxo: capability flags', caps)
  ac.debug('Liamoxo: Python connected', alive)
  ac.debug('Liamoxo: heartbeat age seconds', stale)
  ac.debug('Liamoxo: exhaust outlets', #outlets)
  ac.debug('Liamoxo: flame data source', outletSource)
  ac.debug('Liamoxo: flame length percent', flameValue('length', 100, 25, 300))
  ac.debug('Liamoxo: flame size percent', flameValue('size', 100, 25, 300))
  ac.debug('Liamoxo: flame brightness percent', flameValue('brightness', 100, 0, 300))
  ac.debug('Liamoxo: custom flame colour enabled', customFlameColour())
  ac.debug('Liamoxo: selected flame HEX', flameHex())
  ac.debug('Liamoxo: flame preferences saved', flameSettingsPersistent)
  ac.debug('Liamoxo: flame picker error', flamePickerError ~= '' and flamePickerError or 'None')
  ac.debug('Liamoxo: flame coordinate frame', flameFrame)
  ac.debug('Liamoxo: current car ID', carID or 'Not connected')
  ac.debug('Liamoxo: successful flame emit calls', flameEmitCalls)
  ac.debug('Liamoxo: total requested flame amount', flameEmitAmount)
  ac.debug('Liamoxo: marker draw frames', markerFrames)
  ac.debug('Liamoxo: marker error', markerError ~= '' and markerError or 'None')
  local strength, decay, delay = reverbControls()
  ac.debug('Liamoxo: extra reverb strength', strength)
  ac.debug('Liamoxo: extra reverb decay seconds', decay)
  ac.debug('Liamoxo: extra reverb reflection delay ms', delay)
  ac.debug('Liamoxo: extra reverb group created', reverbGroup ~= nil)
  ac.debug('Liamoxo: native track reverb setting', nativeTrackReverb)
  ac.debug('Liamoxo: native environmental request', nativeReverbGroup and 'Separate native parent; direct WAVs when ungrouped' or 'Direct WAVs')
  ac.debug('Liamoxo: tunnel reflection DSP available', reverbHasEcho)
  if reverbGroup then
    -- Optional actual signal samples for diagnosis. The SDK exposes four
    -- unlabelled values; do not confuse these with parameter readback.
    local ok, a, b, c, d = pcall(function() return reverbGroup:getDSPMetering(0, 'both') end)
    if ok and type(a) == 'number' and type(b) == 'number'
      and type(c) == 'number' and type(d) == 'number'
      and finite(a) and finite(b) and finite(c) and finite(d) then
      reverbMeterStatus = string.format('%.5f / %.5f / %.5f / %.5f', a, b, c, d)
    else reverbMeterStatus = 'Unavailable on this CSP build' end
  end
  ac.debug('Liamoxo: manual DSP meter samples (not parameter readback)', reverbMeterStatus)
  ac.debug('Liamoxo: environmental group source', reverbPosition or 'No group')
  ac.debug('Liamoxo: extra reverb settings saved', reverbSettingsPersistent)
  ac.debug('Liamoxo: extra reverb error', reverbError ~= '' and reverbError or 'None')
  ac.debug('Liamoxo: tunnel response enabled', tunnelEnabled())
  ac.debug('Liamoxo: tunnel intensity percent', tunnelIntensity())
  ac.debug('Liamoxo: enclosure detection', enclosure.status)
  ac.debug('Liamoxo: enclosure response percent', enclosure.response * 100)
  ac.debug('Liamoxo: enclosure roof hits', enclosure.roofHits)
  ac.debug('Liamoxo: enclosure side hits', enclosure.wallHits)
  ac.debug('Liamoxo: enclosure sample count', enclosure.samples)
  ac.debug('Liamoxo: enclosure detector error', enclosure.error ~= '' and enclosure.error or 'None')
  local effectiveStrength, effectiveDecay, _, _, echoGain, feedback = effectiveReverb()
  ac.debug('Liamoxo: tunnel reflection wet gain requested', reverbHasEcho and echoGain or 0)
  ac.debug('Liamoxo: tunnel reflection feedback percent requested', reverbHasEcho and feedback or 0)
  ac.debug('Liamoxo: effective manual wet gain', math.min(1, 0.3 * effectiveStrength / 100))
  ac.debug('Liamoxo: effective manual decay seconds', effectiveDecay)
  if emitter then
    ac.debug('Liamoxo: last emitter size', emitter.size)
    ac.debug('Liamoxo: last emitter intensity', emitter.flameIntensity)
    ac.debug('Liamoxo: emitter color', emitter.color)
  end
  local car = ac.getCar(0)
  local transform = car and flameTransform(car)
  for i, outlet in ipairs(outlets) do
    ac.debug('Liamoxo: outlet ' .. outlet.section .. ' local position', outlet.position)
    ac.debug('Liamoxo: outlet ' .. outlet.section .. ' local direction', outlet.direction)
    if transform then
      ac.debug('Liamoxo: outlet ' .. outlet.section .. ' model frame position', transform:transformPoint(outlet.position))
      ac.debug('Liamoxo: outlet ' .. outlet.section .. ' physics frame position', worldPoint(car, outlet.position))
    end
    if outlet.lastEmitPosition then
      ac.debug('Liamoxo: outlet ' .. outlet.section .. ' last emitted position', outlet.lastEmitPosition)
      ac.debug('Liamoxo: outlet ' .. outlet.section .. ' last emitted velocity', outlet.lastEmitVelocity)
    end
  end
  if ep then
    ac.debug('Liamoxo: Python header valid', uread(ep, 0) == MAGIC and uread(ep, 4) == VERSION)
    ac.debug('Liamoxo: Python epoch', uread(ep, 8))
    ac.debug('Liamoxo: Python heartbeat', uread(ep, 16))
    ac.debug('Liamoxo: Python live telemetry', uread(ep, 80) == 1)
  end
end

local function updateInner(dt)
  if not ep or not cp then return end
  heartbeat = (heartbeat + 1) % 4294967296
  uwrite(cp, 8, heartbeat)
  uwrite(cp, 16, caps)
  uwrite(cp, 20, ready and 1 or 0)
  uwrite(cp, 28, played)
  uwrite(cp, 32, dropped)
  uwrite(cp, 36, errors)
  local valid = uread(ep, 0) == MAGIC and uread(ep, 4) == VERSION
  local nextEpoch = valid and uread(ep, 8) or 0
  if nextEpoch ~= epoch then
    clearOutput()
    epoch, lastHb, stale = nextEpoch, -1, 999
    lastSeq = valid and uread(ep, 12) or 0
    command, reloadCommand, testCommand = 0, 0, 0
    uwrite(cp, 40, 0)
    uwrite(cp, 96, 0)
    uwrite(cp, 100, 0)
    uiPending = false
  end
  uwrite(cp, 12, epoch)
  if not valid then alive = false clearOutput() return end
  local hb = uread(ep, 16)
  if hb ~= lastHb then lastHb, stale = hb, 0 else stale = stale + math.max(dt, 0) end
  alive = stale < 0.5 and ready
  if not uiPending then readOptions() else uiPending = false end
  local sim, car = ac.getSim(), ac.getCar(0)
  local simLive = car ~= nil and not sim.isPaused and not sim.isInMainMenu
    and not sim.isReplayActive and not sim.isReplayOnlyMode and not sim.isShowroomMode
  uwrite(cp, 104, simLive and 1 or 0)
  local active = alive and simLive and options.enabled == 1 and uread(ep, 80) == 1
  local currentID = car and ac.getCarID(0) or ''
  local nextGeneration = uread(ep, 76)
  if currentID ~= carID or nextGeneration ~= generation then
    clearOutput()
    carID, generation = currentID, nextGeneration
    resolveOutlets()
  end
  uwrite(cp, 24, #outlets)
  local seq = uread(ep, 12)
  if not active then
    lastSeq = seq
    clearOutput()
    return
  end
  if dt <= 0 or dt > 0.25 then
    -- Discard queued events and flames after a timing discontinuity, but let
    -- already-started one-shots finish on the audio backend's own clock.
    lastSeq = seq
    bursts = {}
    return
  end
  updateEnclosure(dt, car)
  updateReverbGroup()
  -- Update and clean existing voices before accepting newly queued events.
  local voicesFinished = false
  for i = #voices, 1, -1 do
    local v = voices[i]
    v.age = v.age + dt
    -- Non-looping file events become invalid when playback finishes. An age
    -- deadline can precede the real end after Doppler or delayed audio start.
    if not v.audio:isValid() then
      v.audio:dispose()
      table.remove(voices, i)
      voicesFinished = true
    else
      placeVoice(v, car)
      v.audio.cameraInteriorMultiplier = clamp(options.interior / 100, 0, 5)
      -- Zero volume mutes existing tails, but permits independent flames.
      v.audio.volume = options.volume <= 0 and 0 or v.gain
    end
  end
  if voicesFinished then rebalanceVoiceGains() end
  if options.flames ~= 1 then bursts = {} end
  if bursts[1] and emitter then
    local b = bursts[1]
    b.remaining = b.remaining - dt
    b.accumulator = b.accumulator + dt
    if b.remaining <= 0 then bursts = {}
    elseif b.accumulator >= 0.018 then
      emitFlamesSafely(b, car, math.min(2.5, 1.4 * b.accumulator / 0.018))
      b.accumulator = 0
    end
  end
  local count = (seq - lastSeq) % 4294967296
  if count > SLOTS then dropped = dropped + count - SLOTS count = SLOTS end
  local now = fread(ep, 68)
  for i = count - 1, 0, -1 do
    local expected = (seq - i) % 4294967296
    if expected > 0 then
      local off = HEADER + ((expected - 1) % SLOTS) * STRIDE
      local ptr = ep + off
      if uread(ptr, 0) == expected then
        local e = ffi.new('LiamoxoBackfireEventV1')
        ffi.copy(e, ptr, STRIDE)
        if uread(ptr, 0) == expected and tonumber(e.epoch) == epoch
          and finite(e.when) and now >= e.when and now - e.when < 0.16 then
          startEvent(e, car)
        else dropped = dropped + 1 end
      else dropped = dropped + 1 end
    end
  end
  lastSeq = seq
end

function script.update(dt)
  if not ep or not cp then
    retryTime = retryTime + math.max(0, dt)
    if retryTime >= 0.5 then retryTime = 0 initialise() end
  end
  local ok, err = pcall(updateInner, dt)
  if not ok then
    report(err)
    clearOutput()
    if cp then uwrite(cp, 104, 0) end
  end
  diagnosticTime = diagnosticTime + math.max(0, dt)
  if diagnosticTime >= 0.5 or __monitored then
    diagnosticTime = 0
    pcall(publishDiagnostics)
  end
end

-- Temporary visual probe: never emits particles or touches an audio voice.
-- Uses the same circle/debugLine APIs as CSP's built-in car debug app.
function script.draw3D()
  if not showFlameMarkers or not alive or options.enabled ~= 1 then return end
  local ok, err = pcall(function()
    if not render or not render.circle or not render.debugLine or not render.setDepthMode then
      error('CSP debug drawing APIs unavailable')
    end
    local sim, car = ac.getSim(), ac.getCar(0)
    if not car or sim.isPaused or sim.isReplayActive or sim.isInMainMenu then return end
    local transform = flameTransform(car)
    if not transform or not validVector(sim.cameraPosition) then return end
    -- Visible through bodywork on purpose: these are diagnostic markers.
    render.setDepthMode(render.DepthMode.Off)
    for _, outlet in ipairs(outlets) do
      local pos = transform:transformPoint(outlet.position)
      local dir = transform:transformVector(outlet.direction):normalize()
      if not validVector(pos) or not validVector(dir) then error('Invalid marker transform') end
      local face = sim.cameraPosition - pos
      if face:length() <= 0.001 then face = car.up end
      render.circle(pos, face, 0.025, rgbm(0.2, 1, 0.2, 1))
      -- Crosshair center is the exact POSITION; the line follows DIRECTION.
      local right = transform:transformVector(vec3(1, 0, 0)) * 0.018
      local up = transform:transformVector(vec3(0, 1, 0)) * 0.018
      render.debugLine(pos - right, pos + right, rgbm(0.2, 1, 0.2, 1))
      render.debugLine(pos - up, pos + up, rgbm(0.2, 1, 0.2, 1))
      render.debugLine(pos, pos + dir * 0.3, rgbm(1, 0.7, 0.1, 1))
    end
    markerFrames = markerFrames + 1
  end)
  -- Restore depth even if a diagnostic draw failed. Drawing failures must not
  -- dispose or mute any sound, or disable the normal flame emitter.
  if render and render.setDepthMode and render.DepthMode then
    pcall(render.setDepthMode, render.DepthMode.ReadOnly)
  end
  if not ok then markerError = tostring(err) else markerError = '' end
end

-- Keep the confirmed flame-marker renderer intact. This optional overlay
-- displays the actual cached track probes and never affects audio/detection.
local drawFlameMarkers = script.draw3D
function script.draw3D()
  drawFlameMarkers()
  if not showTunnelProbes or not alive or options.enabled ~= 1 then return end
  local ok, err = pcall(function()
    local sim = ac.getSim()
    if sim.isPaused or sim.isReplayActive or sim.isInMainMenu then return end
    if not render or not render.debugLine or not render.setDepthMode or not render.DepthMode then
      error('CSP probe drawing unavailable')
    end
    render.setDepthMode(render.DepthMode.Off)
    for _, probe in ipairs(enclosure.probes) do
      render.debugLine(probe.position, probe.finish,
        probe.hit and rgbm(0.2, 1, 0.2, 1) or rgbm(1, 0.2, 0.2, 1))
    end
  end)
  if render and render.setDepthMode and render.DepthMode then
    pcall(render.setDepthMode, render.DepthMode.ReadOnly)
  end
  tunnelProbeDrawError = ok and '' or tostring(err)
end

local function slider(key, title, lo, hi, format, integerMode)
  local value, changed = ui.slider(title .. '##' .. key, options[key], lo, hi, format, integerMode)
  if changed then
    options[key] = clamp(value, lo, hi)
    if key == 'min_rpm' then options.max_rpm = math.max(options.max_rpm, options.min_rpm) end
    if key == 'max_rpm' then options.min_rpm = math.min(options.min_rpm, options.max_rpm) end
    sendOptions()
  end
end

local function checkbox(key, title)
  if ui.checkbox(title, options[key] == 1) then
    options[key] = options[key] == 1 and 0 or 1
    sendOptions()
  end
end

function script.windowMain(dt)
  ui.text('AFTERFIRE  /  LIAMOXO  /  CSP v0.1.12 flame customisation')
  ui.separator()
  if initError ~= '' then ui.textWrapped(initError) return end
  if not alive or options.volume == nil then
    ui.textWrapped('Waiting for the Python engine. Enable BackfireAndLaunchControlSoundModByLiamoxo in the Python Apps settings, then start a driving session.')
    return
  end
  checkbox('enabled', 'Mod Enabled')
  ui.sameLine()
  checkbox('flames', 'Exhaust Flames: ' .. (options.flames == 1 and 'ON' or 'OFF'))
  slider('volume', 'Backfire Volume', 0, 500, '%.0f%%', true)
  slider('activity', 'Backfire Activity', 0, 100, '%.0f%%', true)
  slider('min_rpm', 'Minimum RPM', 0, 12000, '%.0f RPM', true)
  slider('max_rpm', 'Maximum RPM', 0, 12000, '%.0f RPM', true)
  local styleNames = {'Subtle', 'Street Performance', 'Aggressive'}
  if ui.button('Style: ' .. styleNames[clamp(options.style, 0, 2) + 1]) then
    options.style = (options.style + 1) % 3 sendOptions()
  end
  ui.textWrapped('Activity sets tendency; style sets density and sequence character.')
  ui.treeNode('Advanced tuning', function()
    slider('density', 'Event Density', 25, 200, '%.0f%%', true)
    slider('duration', 'Initial Burst Decay', 25, 200, '%.0f%%', true)
    slider('interior', 'Cockpit Volume', 0, 500, '%.0f%%', true)
    checkbox('debug', 'Debug Logging')
  end)
  if ui.button('Reload Sounds') then reloadCommand = reloadCommand + 1 sendOptions() end
  ui.sameLine()
  if ui.button('Test Audio') then testCommand = testCommand + 1 sendOptions() end
  ui.text('Sounds: ' .. uread(ep, 72) .. '   Played: ' .. played .. '   Voices: ' .. #voices)
  if uread(ep, 72) == 0 then ui.textWrapped('No compatible WAV files. Add backfire_NUMBER.wav files and press Reload Sounds.') end
  ui.text('Exhaust outlets: ' .. #outlets .. '  |  ' .. outletSource)
  ui.text('Flame coordinates: ' .. flameFrame)
  if ui.checkbox('Show exhaust position markers (diagnostic)', showFlameMarkers) then
    showFlameMarkers = not showFlameMarkers
  end
  ui.text('Flame emit calls: ' .. flameEmitCalls .. '  |  Marker frames: ' .. markerFrames)
  if showFlameMarkers then
    ui.textWrapped('Green crosshair: exact flame spawn point. Orange line: exhaust direction. Markers show through bodywork. Check from a rear external camera, stationary and moving.')
  end
  if markerError ~= '' then ui.textWrapped('Marker drawing: ' .. markerError) end
  if not emitter then ui.textWrapped('Additional flames unavailable on this CSP build.') end
  if #outlets == 0 then ui.textWrapped('Audio uses the car position. Additional flames need valid flames.ini or an app override.') end
  if options.debug == 1 then
    ui.text(string.format('Activity %.2f  Release %.2f  Rate %.1f/s', fread(ep,84), fread(ep,88), fread(ep,92)))
    ui.text('Dropped: ' .. dropped .. '  Errors: ' .. errors)
    if lastError ~= '' then ui.textWrapped(lastError) end
  end
  ui.textWrapped('Ctrl+click a slider to enter an exact value. Settings save automatically.')
end

ac.onRelease(function()
  clearOutput()
  if cp then uwrite(cp, 20, 0) uwrite(cp, 104, 0) end
  if eventRef then ac.disposeMemoryMappedFile(eventRef) end
  if controlRef then ac.disposeMemoryMappedFile(controlRef) end
end)


function script.globalSettings(dt)
  ui.text('SHARED EXHAUST FLAME APPEARANCE')
  ui.textWrapped('These settings affect both Backfire and Launch Control exhaust flames.')
  ui.treeNode('Flame tuning', drawFlameControls)
  ui.separator()
  ui.text('SHARED REVERB & TUNNEL EFFECTS')
  if ui.checkbox('Environmental Reverb (both systems)', shared.flags.reverb) then
    shared.change('reverb', not shared.flags.reverb)
  end
    ui.treeNode('Reverb tuning', function()
      extraReverbSlider('strength', 'Reverb Strength', 0, 100, '%.0f%%', true)
      extraReverbSlider('decay', 'Reverb Decay', 0.2, 3.0, '%.2f s', false)
      extraReverbSlider('reflectionDelay', 'Reflection Delay', 5, 80, '%.0f ms', true)
      ui.textWrapped('Strength sets your outdoor reverb. Automatic response increases its wet level and decay in detected enclosures; 0% disables this extra layer everywhere.')
      if ui.checkbox('Automatic Tunnel Reverb', tunnelEnabled()) then
        tunnelSettings.enabled = not tunnelEnabled()
        shared.change('tunnel', tunnelSettings.enabled)
        resetEnclosure()
        updateReverbGroup()
      end
      tunnelIntensitySlider()
      ui.textWrapped('100% uses the previous manual reverb preset with a corrected delay limit. 0% keeps your outdoor manual reverb in tunnels. Above 100%, an added effect creates distinct tunnel reflections. Outdoor settings stay the same. Wet level is limited and manual decay is capped at 6 seconds.')
      ui.textWrapped(string.format('Enclosure response: %.0f%% — %s', enclosure.response * 100, enclosure.status))
      ui.textWrapped(string.format('Probe hits: ceiling %d/3, sides %d/2 (geometry estimate)', enclosure.roofHits, enclosure.wallHits))
      local effectiveStrength, effectiveDecay, _, _, echoGain, feedback = effectiveReverb()
      ui.textWrapped(reverbGroup and not reverbFailed
        and 'Audio route: manual effects and CSP native reverb use separate stages.'
        or 'Audio route: original playback; additional processing is not active.')
      if reverbGroup then
        if reverbHasEcho then
          ui.textWrapped(string.format('Added tunnel reflections (requested): %.2f gain | %.0f%% feedback | 165 ms spacing', echoGain, feedback))
        else ui.textWrapped('Added reflection DSP unavailable on this CSP build; manual reverb remains available.') end
      end
      local baseStrength = reverbControls()
      ui.textWrapped(string.format('Current reverb boost: %.2fx | decay: %.2f s',
        baseStrength > 0 and effectiveStrength / baseStrength or 1, effectiveDecay))
      if ui.checkbox('Show Tunnel Probes', showTunnelProbes) then showTunnelProbes = not showTunnelProbes end
      if enclosure.error ~= '' then
        ui.textWrapped('Tunnel detection: ' .. enclosure.error)
        if ui.button('Retry Tunnel Detection') then enclosure.error = '' resetEnclosure() end
      end
      if tunnelProbeDrawError ~= '' then ui.textWrapped('Tunnel probes: ' .. tunnelProbeDrawError) end
      if not tunnelSettingsPersistent then ui.textWrapped('Tunnel preferences reset on reload; CSP storage unavailable.') end
      ui.textWrapped('CSP native environmental reverb is also requested. The geometry-based enhancement works independently of native track reverb zones.')
      ui.textWrapped('CSP track reverb: ' .. nativeTrackReverb)
      if options.reverb ~= 1 then ui.textWrapped('Enable Environmental Reverb to use the additional layer.') end
      if not reverbSettingsPersistent then ui.textWrapped('These extra controls will reset on script reload; CSP settings storage is unavailable.') end
      if reverbError ~= '' then
        ui.textWrapped('Extra reverb: ' .. reverbError)
        if ui.button('Retry Extra Reverb') then
          reverbFailed, reverbApplied, reverbError = false, '', ''
          updateReverbGroup()
        end
      end
      if ui.button('Reset Extra Reverb') then
        reverbSettings.strength, reverbSettings.decay, reverbSettings.reflectionDelay = 0, 1.0, 20
        shared.change('strength', 0)
        shared.change('decay', 1.0)
        shared.change('reflectionDelay', 20)
        updateReverbGroup()
      end
    end)
end

return script
