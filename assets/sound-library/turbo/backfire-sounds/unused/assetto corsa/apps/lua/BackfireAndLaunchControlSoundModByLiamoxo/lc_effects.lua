-- Tunnel probes and DSP parameterisation adapted from the supplied Backfire
-- v0.1.12. One native looping source, read-only outlets, unchanged WAV bytes.
local shared = require('liamoxo_shared')
return function(options, report)
local clamp = function(x, lo, hi) return math.max(lo, math.min(hi, x)) end
local finite = function(x) return x == x and x > -math.huge and x < math.huge end
local FADE_IN_SECONDS, FADE_OUT_SECONDS = 0.2, 0.4
local root = ac.getFolder(ac.FolderID.Root)
local folders = {'Car Engine Launch Sounds', 'Generic 2 Step Sounds'}
local soundDir = ''
local outlets, emitter = {}, nil
local audio, playing, started = nil, false, 0
local grouped, fadeGain, fadeFrom, fadeTo, fadeTime = false, 0, 0, 0, 0
local lastBin, flameCooldown, flameError, timelineError = nil, 0, '', ''
local frameAvailable, detectorRetry = true, 0
local envelope, duration, step, peak = {}, 0, 0, 0
local reverbGroup, nativeReverbGroup
local reverbHasEcho, reverbMeterStatus, reverbApplied = false, 'Not sampled', ''
local reverbError, reverbFailed, reverbPosition = '', false, nil
local positionReverbGroup
local reverbSettings = setmetatable({}, {__index=function(_, k)
  return options[k == 'reflectionDelay' and 'reflection_delay' or k]
end})
local tunnelSettings = setmetatable({}, {__index=function(_, k)
  return k == 'enabled' and options.tunnel == 1 or k == 'intensity' and options.tunnel_intensity
end})
local enclosure = {response=0, target=0, timer=0, status='Not sampled', error='',
  roofHits=0, wallHits=0, samples=0, probes={}}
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


local function modelFrame(car) return car.bodyTransform or car.transform end
positionReverbGroup = function(group, car)
  local p, d = car.position, car.look
  if #outlets > 0 then
    local frame = modelFrame(car)
    p = frame:transformPoint(outlets[1].position)
    d = frame:transformVector(outlets[1].direction):normalize()
  end
  group:setPosition(p, d, car.up, car.velocity)
  reverbPosition = p:clone()
end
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
  -- Called only AFTER original sources have been cleared on session resets.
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
    if nativeReverbGroup then
      -- Fade after the manual DSP so both the dry loop and its processed tail
      -- follow the envelope, without changing the gain driving the effects.
      nativeReverbGroup.volume = reverbGroup.volume * (grouped and fadeGain or 1)
    end
    if reverbFailed then return end
    -- Track the source even between launch activations, while the group renders tails.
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
    -- Do not dispose the group: playing original sources are its children.
    -- New sources fall back to the original path; existing children finish.
    reverbError, reverbFailed = tostring(err), true
  end
end

local function acquireReverbGroup(car)
  local strength, decay, delay, lateDelay, echoGain, feedback = effectiveReverb()
  if reverbFailed then return nil end
  if reverbGroup then return reverbGroup end
  local created, nativeCreated
  local ok, err = pcall(function()
    if not ac.AudioEvent.group or not ac.AudioDSP or not ac.AudioDSP.SFXReverb
      or not ac.AudioDSP.Limiter then error('Additional reverb DSP APIs unavailable on this CSP build') end
    -- Retain one native environmental request, on a separate parent with
    -- no manual DSP. Original WAVs still receive 3D attenuation only once.
    nativeCreated = ac.AudioEvent.group({use3D=false, dsp={}}, options.reverb == 1)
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
    -- Post-reverb limiter protects this app's gain-adjusted mix, with no
    -- maximizer boost. Strength 0 keeps the additional reverb wet level muted.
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

local function loadLaunchAudio(filename, car)
  local params = {filename=soundDir .. filename,
    use3D=true, useOcclusion=true, loop=true, minDistance=2, maxDistance=180,
    dopplerEffect=0}
  local group = acquireReverbGroup(car)
  if group then
    params.group = group
    -- One environmental request per route. The separate native parent owns it
    -- for grouped sources; direct/fallback sources retain the original request.
    local ok, audio = pcall(ac.AudioEvent.fromFile, params, false)
    if ok and audio and audio:isValid() then return audio, true end
    if ok and audio then pcall(function() audio:dispose() end) end
    reverbError = ok and 'Grouped WAV did not load; original playback used' or tostring(audio)
    reverbFailed = true
    params.group = nil
  end
  -- This is exactly the original file creation configuration.
  return ac.AudioEvent.fromFile(params, options.reverb == 1), false
end


local api = {}
function api.resolveOutlets()
  outlets, emitter, flameError, timelineError = {}, nil, '', ''
  if ac.INIConfig and ac.INIConfig.carData then
    local ok, result = pcall(function()
      return collectDefinitions(ac.INIConfig.carData(0, 'flames.ini'), 'FLAME_')
    end)
    if ok then outlets = result else report('Exhaust lookup: ' .. tostring(result)) end
  end
  return #outlets
end

function api.stop()
  -- Mute the complete route before disposing its children. Disposing the DSP
  -- buffers prevents a previous activation's tail returning on the next one.
  if reverbGroup then pcall(function() reverbGroup.volume = 0 end) end
  if nativeReverbGroup then pcall(function() nativeReverbGroup.volume = 0 end) end
  if audio then
    pcall(function() audio.volume = 0; audio:stop() end)
    pcall(function() audio:dispose() end)
    audio = nil
  end
  playing, lastBin, flameCooldown = false, nil, 0
  grouped, fadeGain, fadeFrom, fadeTo, fadeTime = false, 0, 0, 0, 0
  forgetReverbGroup()
  enclosure.error, detectorRetry = '', 0
end

function api.prepare(name, car, data)
  if audio then return end
  soundDir = root .. '/apps/python/BackfireAndLaunchControlSoundModByLiamoxo/Sounds/'
    .. folders[options.category + 1] .. '/'
  envelope, duration, step, peak = data.values, data.duration, data.step, data.peak
  audio, grouped = loadLaunchAudio(name, car)
  if not audio or not audio:isValid() then
    api.stop()
    error('Selected WAV could not be loaded by CSP')
  end
  audio.volume = 0
  audio.cameraExteriorMultiplier, audio.cameraTrackMultiplier = 1, 1
  audio.cameraInteriorMultiplier = clamp(options.interior / 100, 0, 5)
  positionReverbGroup(audio, car)
end

function api.start()
  if playing then return end
  if not audio or not audio:isValid() then error('Loop source unavailable') end
  audio:seek(0)
  audio:start()
  playing, lastBin = true, nil
  started = started + 1
end

local function emitFlame(car, strength)
  if flameError ~= '' or #outlets == 0 or not car.bodyTransform then return end
  local ok, err = pcall(function()
    if not emitter then
      if not ac.Particles or not ac.Particles.Flame then error('CSP flames API unavailable') end
      emitter = ac.Particles.Flame({color=rgbm(1, 1, 1, 1.6), size=0.10,
        temperatureMultiplier=1, flameIntensity=1.1, carIndex=0})
    end
    -- Visual-only tint/size/length; defaults reproduce the original emit call.
    local appearance = shared.flames
    local brightness = shared.flameValue('brightness', 100, 0, 300) / 100
    if appearance.customColour == true then
      emitter.color = rgbm(shared.flameValue('red', 1, 0, 1),
        shared.flameValue('green', 1, 0, 1),
        shared.flameValue('blue', 1, 0, 1), 1.6 * brightness)
      emitter.temperatureMultiplier = 3.0
    else
      emitter.color = rgbm(1, 1, 1, 1.6 * brightness)
      emitter.temperatureMultiplier = 1
    end
    emitter.flameIntensity = 1.1 + 1.3 * strength
    for _, outlet in ipairs(outlets) do
      local pos = car.bodyTransform:transformPoint(outlet.position)
      local dir = car.bodyTransform:transformVector(outlet.direction)
      if not validVector(pos) or not validVector(dir) or dir:length() < 0.001 then
        error('Invalid exhaust model transform')
      end
      dir:normalize()
      emitter.size = clamp(outlet.size * outlet.sizeMultiplier * (0.9 + 0.35 * strength), 0.035, 0.18)
        * shared.flameValue('size', 100, 25, 300) / 100
      emitter:emit(pos, car.velocity + dir * ((1.4 + 2.0 * strength)
        * shared.flameValue('length', 100, 25, 300) / 100), 2 + 3 * strength)
    end
  end)
  if not ok then
    flameError, emitter = tostring(err), nil
    report('Flames unavailable: ' .. flameError)
  end
end

local function updateFlames(dt, car)
  if options.flames ~= 1 or not playing or #envelope == 0 or duration <= 0 or step <= 0 then
    lastBin, flameCooldown = nil, 0
    return
  end
  local ok, position = pcall(function() return audio:getTimelinePosition() end)
  if not ok or not position or not finite(position) or position < 0 then
    timelineError = 'Audio playhead unavailable: synchronised flames suppressed'
    return
  end
  timelineError = ''
  local index = math.min(#envelope, math.floor((position % duration) / step) + 1)
  flameCooldown = math.max(0, flameCooldown - dt)
  local first = lastBin and lastBin < index and lastBin + 1 or index
  if first <= index and flameCooldown <= 0 then
    local strength = 0
    for i = first, index do
      local value = envelope[i] or 0
      local previous = envelope[i > 1 and i - 1 or #envelope] or 0
      -- Native playhead + the unmodified file's amplitude transients. No
      -- random event scheduler and no splitting of embedded pops.
      if value >= 0.4 and value - previous >= 0.12 then strength = math.max(strength, value) end
    end
    if strength > 0 then emitFlame(car, strength); flameCooldown = 0.045 end
  end
  lastBin = index
end

function api.update(dt, car, playRequested)
  if not audio then return end
  if not audio:isValid() then error('Native loop became invalid') end
  if playing then
    local target = playRequested and 1 or 0
    local FADE_SECONDS = target == 1 and FADE_IN_SECONDS or FADE_OUT_SECONDS
    if target ~= fadeTo then
      -- Start at the last applied gain. This frame's dt belongs to the
      -- preceding interval, so advance the new ramp on subsequent frames.
      fadeFrom, fadeTo, fadeTime = fadeGain, target, 0
    elseif fadeTime < FADE_SECONDS then
      fadeTime = math.min(FADE_SECONDS, fadeTime + dt)
      if fadeTime + 1e-9 >= FADE_SECONDS then fadeTime = FADE_SECONDS end
      fadeGain = fadeFrom + (fadeTo - fadeFrom) * (fadeTime / FADE_SECONDS)
    end
    if fadeTo == 0 and fadeTime == FADE_SECONDS then
      api.stop()
      return
    end
  end
  frameAvailable = car.bodyTransform ~= nil
  if enclosure.error ~= '' then
    detectorRetry = detectorRetry - dt
    if detectorRetry <= 0 then enclosure.error, enclosure.timer = '', 0 end
  end
  local previousError = enclosure.error
  updateEnclosure(dt, car)
  if enclosure.error ~= '' and previousError == '' then
    report('Tunnel detector: ' .. enclosure.error)
    detectorRetry = 2
  end
  updateReverbGroup()
  positionReverbGroup(audio, car)
  audio.cameraInteriorMultiplier = clamp(options.interior / 100, 0, 5)
  local gain = clamp(options.volume / 100, 0, 5)
  if not reverbGroup then
    -- DSP unavailable: keep the fallback PCM source under a conservative
    -- peak ceiling. The status explicitly reports this reduced-gain route.
    gain = math.min(gain, 0.90 / math.max(0.001, peak * math.max(1, options.interior / 100)))
  end
  audio.volume = playing and gain * (grouped and 1 or fadeGain) or 0
  if playRequested then updateFlames(dt, car)
  else lastBin, flameCooldown = nil, 0 end
end

function api.ready() return audio ~= nil end
function api.playing() return playing end
function api.fadingOut() return playing and fadeTo == 0 end
function api.starts() return started end
function api.outletCount() return #outlets end
function api.tunnelResponse() return enclosure.response end
function api.nativeReverbStatus() return nativeTrackReverb end
function api.details()
  if reverbError ~= '' then
    return (reverbGroup and 'Reverb update failed: ' or 'DSP fallback: ') .. reverbError
  end
  if flameError ~= '' then return 'Flames: ' .. flameError end
  if timelineError ~= '' then return timelineError end
  if options.flames == 1 and #outlets == 0 then return 'No valid flames.ini exhaust outlets; flames suppressed' end
  if options.flames == 1 and not frameAvailable then return 'Vehicle graphics frame unavailable; flames suppressed' end
  if enclosure.error ~= '' then return 'Tunnel detection unavailable; retrying' end
  return enclosure.status
end
return api
end
