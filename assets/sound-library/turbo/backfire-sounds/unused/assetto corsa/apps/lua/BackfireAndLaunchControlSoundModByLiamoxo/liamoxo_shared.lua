-- The only visual/environmental control state for the unified application.
-- Original storage key retained for the existing backfire flame picker.
local shared = {flames={length=100, size=100, brightness=100,
  customColour=false, red=1, green=1, blue=1}, flamePersistent=false,
  reverb={strength=0, decay=1, reflectionDelay=20},
  tunnel={enabled=true, intensity=100}, flags={reverb=true}, onChange=nil}
-- Preserve the ORIGINAL ac.storage values as immutable global fallbacks.
-- An active per-car preset is a plain Lua table and never silently rewrites
-- those defaults just because the driver changes the colour picker.
local function copyFlame(src)
  local result = {}
  for key, value in pairs(shared.flames) do
    if src and src[key] ~= nil then result[key] = src[key]
    else result[key] = value end
  end
  return result
end
local persistentFlame
if ac.storage then
  local ok, result = pcall(ac.storage, shared.flames, 'liamoxo-flame-appearance-v1')
  if ok and result then persistentFlame, shared.flamePersistent = result, true end
end
shared.flameDefaults = copyFlame(persistentFlame or shared.flames)
shared.flames = copyFlame(shared.flameDefaults)
shared.flameRevision = 0
function shared.flameValue(key, default, lo, hi)
  local n = tonumber(shared.flames[key])
  if not n or n ~= n or n == math.huge or n == -math.huge then return default end
  return math.max(lo, math.min(hi, n))
end
function shared.syncFromLaunch(o)
  -- Pure value synchronisation. Never touch sound handles or physics state.
  shared.reverb.strength = o.strength
  shared.reverb.decay = o.decay
  shared.reverb.reflectionDelay = o.reflection_delay
  shared.tunnel.enabled = o.tunnel == 1
  shared.tunnel.intensity = o.tunnel_intensity
  shared.flags.reverb = o.reverb == 1
end
function shared.change(key, value)
  if shared.onChange then shared.onChange(key, value) end
end
return shared
