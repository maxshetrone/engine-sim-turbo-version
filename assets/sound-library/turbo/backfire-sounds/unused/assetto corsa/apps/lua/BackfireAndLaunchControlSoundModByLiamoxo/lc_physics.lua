-- Host-side lifecycle and guarded commands for the global 333 Hz worker.
local Shared = require('lc_physics_shared')
local M = {}
function M.new(report)
  local s = {channel=nil, guard=0, heartbeat=0, lastTick=-1,
    stale=0, starting=0, failure='', disposed=false}
  local key = 'Liamoxo.LaunchControl.Physics.203.' .. tostring(s)

  function s:command(active, target, gas)
    local c = self.channel
    if not c then return end
    self.guard = (self.guard + 2) % 4294967296
    c.commandGuard = self.guard + 1
    c.active, c.target, c.gas = active and 1 or 0, target or 0, gas or 0
    self.heartbeat = (self.heartbeat + 1) % 4294967296
    c.heartbeat = self.heartbeat
    c.commandGuard = self.guard
  end

  function s:release() self:command(false, 0, 0) end

  function s:fail(err)
    if self.disposed or self.failure ~= '' then return end
    self.failure = tostring(err)
    self:release()
    if self.channel then self.channel.shutdown = 1 end
    report('RPM physics worker: ' .. self.failure)
  end

  function s:ready(dt, allowed)
    if self.disposed then return false, 'Physics worker disposed' end
    if not allowed then self:release(); return false, '' end
    if self.failure ~= '' then return false, self.failure end
    if not self.channel then
      local ok, err = pcall(function()
        self.channel = Shared(key)
        self.channel.workerState, self.channel.workerTick = 0, 0
        self.channel.expired, self.channel.shutdown = 0, 0
        self.channel.writeCount, self.channel.writtenRPM, self.channel.error = 0, 0, ''
        self:release()
        -- The SDK documents worker.terminate() INSIDE the worker. It does not
        -- promise a returned host handle, so shutdown travels through the
        -- shared channel and must not depend on an undocumented return value.
        physics.startPhysicsWorker('lc_physics_worker', {key=key}, function(errorMessage)
          if not self.disposed then self:fail(errorMessage or 'Physics worker stopped') end
        end)
      end)
      if not ok then self:fail(err); return false, self.failure end
    end
    local c = self.channel
    if c.workerState == 2 then
      self:fail(c.error ~= '' and c.error or 'Engine RPM write failed')
      return false, self.failure
    end
    if c.expired ~= 0 then return false, 'RPM command timed out; release the launch button to arm' end
    local tick = tonumber(c.workerTick)
    if tick ~= self.lastTick then self.lastTick, self.stale = tick, 0
    else self.stale = self.stale + math.max(0, dt) end
    if c.workerState ~= 1 or tick == 0 then
      self.starting = self.starting + math.max(0, dt)
      if self.starting >= 1 then self:fail('Physics worker did not start') end
      return false, self.failure ~= '' and self.failure or 'Starting physics RPM control'
    end
    self.starting = 0
    if self.stale >= 0.25 then
      self:fail('Physics worker heartbeat stopped')
      return false, self.failure
    end
    return true, ''
  end

  function s:dispose()
    self:release()
    self.disposed = true
    if self.channel then self.channel.shutdown = 1 end
  end
  return s
end
return M
