-- Identical typed layout in the global app and its physics-thread worker.
-- One channel per parent instance prevents reloaded companions sharing control.
return function(key)
  return ac.connect{
    ac.StructItem.key(key),
    commandGuard=ac.StructItem.uint32(),
    heartbeat=ac.StructItem.uint32(),
    active=ac.StructItem.uint32(),
    target=ac.StructItem.float(),
    gas=ac.StructItem.float(),
    shutdown=ac.StructItem.uint32(),
    workerState=ac.StructItem.uint32(),
    workerTick=ac.StructItem.uint32(),
    expired=ac.StructItem.uint32(),
    writeCount=ac.StructItem.uint32(),
    writtenRPM=ac.StructItem.float(),
    error=ac.StructItem.string(256)
  }
end
