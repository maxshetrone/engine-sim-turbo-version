-- Pure control logic. Uses observed RPM; never substitutes a display override.
local M = {}
M.DELAY, M.THROTTLE = 0.0, 0.95
M.states = {DISABLED=0, WAITING=1, RISING=2, THROTTLE=3, DELAY=4,
  PLAYING=5, UNAVAILABLE=6, RELEASE=7, LOADING=8, MISSING=9, ERROR=10}
function M.new()
  local s = {elapsed=0, atRPM=false, playing=false, qualifying=false, held=false,
    needsRelease=false, state=0, captured=false, captureTarget=nil}

  function s:cancelAudio()
    self.elapsed, self.atRPM, self.playing, self.qualifying = 0, false, false, false
  end

  function s:reset(requireRelease)
    self:cancelAudio()
    self.captured, self.captureTarget = false, nil
    self.held = false
    if requireRelease then self.needsRelease = true end
  end

  function s:gate(dt, enabled, held, gas, rpm, target, available, soundReady)
    self.held = false
    if not available or dt <= 0 or dt > 0.25 then
      self:reset(true)
      self.state = M.states.UNAVAILABLE
    elseif not enabled then
      self:reset(false)
      if not held then self.needsRelease = false end
      self.state = M.states.DISABLED
    elseif self.needsRelease then
      self:cancelAudio()
      if not held then self.needsRelease = false end
      self.state = M.states.RELEASE
    elseif not held then
      self:reset(false)
      self.state = M.states.WAITING
    else
      self.held = true  -- Limiter authority depends on button, never on 95% gas.
      local enter = math.max(60, target * 0.02)
      local leave = math.max(120, target * 0.04)
      local distance = math.abs(rpm - target)
      if self.atRPM then self.atRPM = distance <= leave
      else self.atRPM = distance <= enter end
      if gas < M.THROTTLE then
        self:cancelAudio()
        self.state = M.states.THROTTLE
      elseif not self.atRPM then
        self:cancelAudio()
        self.state = M.states.RISING
      elseif not soundReady then
        self.elapsed, self.playing, self.qualifying = 0, false, false
        self.state = M.states.LOADING
      else
        -- The first qualifying observation establishes time zero. Its dt
        -- belongs to the preceding interval, whose conditions are unknown.
        if not self.qualifying then self.elapsed, self.qualifying = 0, true
        else self.elapsed = math.min(M.DELAY, self.elapsed + dt) end
        self.playing = self.elapsed + 1e-9 >= M.DELAY
        self.state = self.playing and M.states.PLAYING or M.states.DELAY
      end
    end
    return self.held, self.playing
  end

  function s:holdRPM(rpm, gas, target)
    -- Capture only after the real engine has reached the target naturally.
    -- The physics worker then writes the target, never a predictive undershoot.
    -- Its SDK has no live engine-RPM getter: graphics-rate telemetry is used
    -- only to enter/leave the hold, not as feedback at each physics substep.
    if self.captureTarget ~= target then
      self.captured, self.captureTarget = false, target
    end
    if gas < M.THROTTLE or rpm < target - math.max(150, target * 0.05) then
      self.captured = false
    end
    if gas >= M.THROTTLE and rpm >= target then self.captured = true end
    if gas > 0 and (self.captured or rpm > target) then return target end
    return nil
  end
  return s
end
return M
