-- Standalone physical button capture. Never reads/writes vehicle bindings.
local M = {}
local gamepadButtons = {}
for i = 0, 19 do gamepadButtons[#gamepadButtons+1] = 2^i end
local directions = {'Up', 'Right', 'Down', 'Left'}
local function integer(v, lo, hi)
  return type(v) == 'number' and v == math.floor(v) and v >= lo and v <= hi
end
local function guid(v)
  if type(v) ~= 'string' then return nil end
  v = v:lower()
  local bare = v:match('^%{(.-)%}$') or v
  if #bare ~= 36 or not bare:match('^%x%x%x%x%x%x%x%x%-%x%x%x%x%-%x%x%x%x%-%x%x%x%x%-%x%x%x%x%x%x%x%x%x%x%x%x$') then return nil end
  return bare
end

-- Capture reads an instance GUID directly from the live device, whereas a
-- reverse lookup can reject the saved, lowercased/braced representation.
-- Compare canonical identities from the same enumeration API used to capture.
-- Resolve afresh so reconnects and changed indices never select another device.
local function resolveJoystick(device)
  if not ac.getJoystickCount or not ac.getJoystickInstanceGUID then
    error('DirectInput device enumeration API unavailable')
  end
  local count = ac.getJoystickCount()
  if not integer(count, 0, 256) then error('Invalid DirectInput device count') end
  local expected = guid(device)
  for joy = 0, count - 1 do
    if guid(ac.getJoystickInstanceGUID(joy)) == expected then return joy end
  end
  error('Assigned device disconnected; reconnect it or reassign')
end
function M.valid(b)
  if type(b) ~= 'table' or not integer(b.kind, 1, 4) then return false end
  if b.kind == 1 then return guid(b.device) ~= nil and integer(b.button, 0, 4095) end
  if b.kind == 2 then
    return guid(b.device) ~= nil and integer(b.button, 0, 15) and integer(b.direction, 0, 3)
  end
  if b.kind == 3 then
    if not integer(b.slot, 0, 7) then return false end
    for _, value in ipairs(gamepadButtons) do if b.button == value then return true end end
    return false
  end
  return integer(b.button, 8, 254) and b.button ~= 27
end
local function boolean(v)
  if type(v) ~= 'boolean' then error('Input API did not return a button state') end
  return v
end
local function povDirection(value)
  if not integer(value, 0, 36000) then return nil end
  if value <= 4500 or value > 31500 then return 0 end
  if value <= 13500 then return 1 end
  if value <= 22500 then return 2 end
  return 3
end
local function keyName(key)
  local names = {[8]='Backspace',[9]='Tab',[13]='Enter',[19]='Pause',
    [20]='Caps Lock',[32]='Space',[33]='Page Up',[34]='Page Down',[35]='End',
    [36]='Home',[37]='Left',[38]='Up',[39]='Right',[40]='Down',[45]='Insert',
    [46]='Delete',[91]='Left Windows',[92]='Right Windows',
    [160]='Left Shift',[161]='Right Shift',[162]='Left Ctrl',[163]='Right Ctrl',
    [164]='Left Alt',[165]='Right Alt'}
  if names[key] then return names[key] end
  if key >= 48 and key <= 57 or key >= 65 and key <= 90 then return string.char(key) end
  if key >= 112 and key <= 135 then return 'F' .. (key - 111) end
  return 'Key ' .. key
end

-- Enumerate buttons, not axes: steering, pedals and a resting mouse click
-- cannot become an accidental launch assignment.
local function scan()
  local states, warnings, channels = {}, {}, 0
  local function add(key, b, down) states[#states+1] = {key=key, binding=b, down=boolean(down)} end
  if ac.getJoystickCount and ac.getJoystickInstanceGUID and ac.getJoystickButtonsCount
    and ac.getJoystickDpadsCount and ac.isJoystickButtonPressed and ac.getJoystickDpadValue then
    local ok, count = pcall(ac.getJoystickCount)
    if ok and integer(count, 0, 256) then
      channels = channels + 1
      for joy = 0, count - 1 do
        local success, err = pcall(function()
          local id = guid(ac.getJoystickInstanceGUID(joy))
          if not id then error('Device has no persistent instance GUID') end
          local name = ac.getJoystickName and ac.getJoystickName(joy) or 'DirectInput device'
          local buttons, dpads = ac.getJoystickButtonsCount(joy), ac.getJoystickDpadsCount(joy)
          if not integer(buttons, 0, 4096) or not integer(dpads, 0, 16) then error('Invalid device button count') end
          for button = 0, buttons - 1 do
            add('j/'..id..'/'..button, {kind=1,device=id,button=button,name=name},
              ac.isJoystickButtonPressed(joy, button))
          end
          for pov = 0, dpads - 1 do
            local direction = povDirection(ac.getJoystickDpadValue(joy, pov))
            for d = 0, 3 do
              add('p/'..id..'/'..pov..'/'..d, {kind=2,device=id,button=pov,direction=d,name=name},
                direction == d)
            end
          end
        end)
        if not success then warnings[#warnings+1] = tostring(err) end
      end
    elseif not ok then warnings[#warnings+1] = tostring(count) end
  end
  if ac.isGamepadButtonPressed then
    channels = channels + 1
    for slot = 0, 7 do
      for _, button in ipairs(gamepadButtons) do
        local ok, down = pcall(ac.isGamepadButtonPressed, slot, button)
        if ok and type(down) == 'boolean' then
          add('g/'..slot..'/'..button, {kind=3,slot=slot,button=button,name='Controller '..(slot+1)}, down)
        end
      end
    end
  end
  if ac.isKeyDown then
    channels = channels + 1
    for key = 8, 254 do
      -- Use distinct left/right modifiers instead of their generic aliases.
      if key ~= 27 and key ~= 16 and key ~= 17 and key ~= 18 then
        local ok, down = pcall(ac.isKeyDown, key)
        if ok and type(down) == 'boolean' then
          add('k/'..key, {kind=4,button=key,name=keyName(key)}, down)
        end
      end
    end
  end
  if channels == 0 or #states == 0 then
    error('Button detection APIs unavailable; use CSP 0.2.11 or newer')
  end
  return states, table.concat(warnings, '; ')
end

function M.new()
  local s = {binding=nil, capturing=false, previous={}, elapsed=0}
  function s:invalidate() end -- Device GUID lookup is fresh on every read.
  function s:setBinding(b)
    if b and not M.valid(b) then error('Invalid saved launch binding') end
    self.binding = b
  end
  function s:read()
    local b = self.binding
    if not b then return false, false, 'Press the assignment button in the Python app', 'Not assigned' end
    local ok, down, source = pcall(function()
      if b.kind == 1 or b.kind == 2 then
        local joy = resolveJoystick(b.device)
        if b.kind == 1 then
          local count = ac.getJoystickButtonsCount(joy)
          if not integer(count, 1, 4096) or b.button >= count then error('Assigned button is unavailable') end
          return boolean(ac.isJoystickButtonPressed(joy, b.button)), (b.name or 'Device')..' - Button '..(b.button+1)
        end
        local count = ac.getJoystickDpadsCount(joy)
        if not integer(count, 1, 16) or b.button >= count then error('Assigned D-pad is unavailable') end
        local value = ac.getJoystickDpadValue(joy, b.button)
        if not integer(value, -1, 36000) then error('Invalid D-pad state') end
        return povDirection(value) == b.direction, (b.name or 'Device')..' - D-pad '..(b.button+1)..' '..directions[b.direction+1]
      end
      if b.kind == 3 then
        if not ac.isGamepadButtonPressed then error('Controller API unavailable') end
        return boolean(ac.isGamepadButtonPressed(b.slot, b.button)), 'Controller '..(b.slot+1)..' - saved button'
      end
      if not ac.isKeyDown then error('Keyboard input API unavailable') end
      return boolean(ac.isKeyDown(b.button)), 'Keyboard - '..keyName(b.button)
    end)
    if not ok then return false, false, tostring(down), 'Input unavailable' end
    return down, true, '', source
  end
  function s:startCapture()
    self:cancelCapture()
    local ok, states, warnings = pcall(scan)
    if not ok then return false, tostring(states) end
    self.previous, self.elapsed, self.capturing = {}, 0, true
    for _, state in ipairs(states) do self.previous[state.key] = state.down end
    return true, warnings
  end
  function s:cancelCapture()
    self.capturing, self.previous, self.elapsed = false, {}, 0
  end
  function s:capture(dt)
    if not self.capturing then return nil end
    if ac.isKeyDown then
      local ok, down = pcall(ac.isKeyDown, 27)
      if ok and down == true then self:cancelCapture(); return 3, nil, 'Assignment cancelled; previous binding kept' end
    end
    self.elapsed = self.elapsed + math.max(0, math.min(0.25, dt))
    if self.elapsed >= 15 then
      self:cancelCapture(); return 4, nil, 'Assignment timed out; previous binding kept'
    end
    local ok, states = pcall(scan)
    if not ok then self:cancelCapture(); return 5, nil, tostring(states) end
    local nextPrevious = {}
    for _, state in ipairs(states) do
      nextPrevious[state.key] = state.down
      -- Already-held buttons, including a button on a newly attached device,
      -- must be released before they can produce the next assignment edge.
      if state.down and self.previous[state.key] == false then
        self:cancelCapture()
        return 2, state.binding, 'Button detected; saving assignment'
      end
    end
    self.previous = nextPrevious
    return nil
  end
  return s
end
return M
