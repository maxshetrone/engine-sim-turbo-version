-- CSP physics.startPhysicsWorker context: script.update runs at 333 Hz.
-- No WAV work, input enumeration, frame-based RPM prediction or allocations
-- in the hot path. ac.getCar().rpm is graphics-rate here too; do not use it
-- as if it were fresh engine feedback on every physics tick.
local shared = require('lc_physics_shared')(assert(__input and __input.key,
  'Physics worker channel missing'))
local lastHeartbeat, stale, failed = -1, 999, false
local function finite(v)
  return type(v) == 'number' and v == v and v > -math.huge and v < math.huge
end
local function fail(err)
  failed = true
  shared.writtenRPM, shared.error, shared.workerState = 0, tostring(err), 2
end
if not physics or not physics.setEngineRPM then
  fail('Engine RPM setter unavailable in CSP physics worker')
else shared.workerState = 1 end

function script.update(dt)
  shared.workerTick = (shared.workerTick + 1) % 4294967296
  shared.writtenRPM = 0
  if shared.shutdown ~= 0 then
    shared.workerState = 0
    worker.terminate()
    return
  end
  if failed then return end
  if not finite(dt) or dt <= 0 or dt > 0.05 then
    stale, shared.expired = 999, 1
    return
  end
  local guard = tonumber(shared.commandGuard)
  if guard % 2 ~= 0 then stale = stale + dt; return end
  local heartbeat, active = tonumber(shared.heartbeat), tonumber(shared.active)
  local target, gas = tonumber(shared.target), tonumber(shared.gas)
  if guard ~= tonumber(shared.commandGuard) then stale = stale + dt; return end
  if heartbeat ~= lastHeartbeat then
    lastHeartbeat, stale = heartbeat, 0
    if active == 0 then shared.expired = 0 end
  else stale = stale + dt end
  if stale >= 0.2 and active == 1 then shared.expired = 1 end
  if shared.expired ~= 0 or active ~= 1 or not finite(target) or target < 1500
    or target > 18000 or not finite(gas) or gas <= 0 or gas > 1.001 then return end
  local sim, car = ac.getSim(), ac.getCar(0)
  if not car or car.physicsAvailable == false or car.isAIControlled or sim.isOnlineRace
    or sim.isPaused or sim.isInMainMenu or sim.isReplayActive or sim.isReplayOnlyMode
    or sim.isShowroomMode then return end
  local minimum, maximum = tonumber(car.rpmMinimum), tonumber(car.rpmLimiter)
  if not finite(minimum) or not finite(maximum) or minimum < 0
    or target < math.max(1500, minimum + 300) or target > maximum - 100 then return end
  local ok, err = pcall(physics.setEngineRPM, 0, target)
  if not ok then fail(err); return end
  shared.writtenRPM = target
  shared.writeCount = (shared.writeCount + 1) % 4294967296
end
