-- One CSP Lua companion: retain the two tested engines as module instances.
-- Each module has its own local `script` table so callbacks never overwrite.
local backfire = require('bf_companion')
local launch = require('lc_companion')
local carPresets = require('car_presets_bridge')
local lastPresetError = ''
local function safePresetUpdate(dt)
  -- Optional quality-of-life bridge must never interrupt the proven engines.
  local ok, err = pcall(carPresets.update, dt)
  if not ok and tostring(err) ~= lastPresetError then
    lastPresetError = tostring(err)
    ac.log('[Liamoxo Car Presets] Non-fatal preset sync error: ' .. lastPresetError)
  elseif ok then lastPresetError = '' end
end
local activeTab = 1
function script.simUpdate(dt)
  if launch.simUpdate then launch.simUpdate(dt) end
end
function script.update(dt)
  if backfire.update then backfire.update(dt) end
  safePresetUpdate(dt)
end
function script.draw3D()
  if backfire.draw3D then backfire.draw3D() end
end
function script.windowMain(dt)
  if ui.button('Global Settings') then activeTab = 1 end
  ui.sameLine()
  if ui.button('Exhaust Backfire') then activeTab = 2 end
  ui.sameLine()
  if ui.button('Launch Control') then activeTab = 3 end
  ui.separator()
  if activeTab == 1 then
    backfire.globalSettings(dt)
  elseif activeTab == 2 then
    backfire.windowMain(dt)
  else
    launch.windowMain(dt)
  end
  -- Publish colour-picker edits immediately after the CSP UI handles them.
  safePresetUpdate(0)
end
