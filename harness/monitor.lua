-- Autoboot script for the harness. Every 2 s of emulated time it appends the 68020 PC to
-- pc.log (a stuck PC tells a hang from a slow step). If cmd.lua in the working directory
-- changes, it is run once: a way to poke the running machine from outside.
-- With CADMUS_FAST=1 the machine runs unthrottled.
local f = io.open("pc.log", "w")
local last = ""
local lastt = -10
local cpu = manager.machine.devices[":maincpu"]
if os.getenv("CADMUS_FAST") == "1" then
  manager.machine.video.throttled = false
end
monitor_hook = emu.register_periodic(function()
  local t = manager.machine.time.seconds
  if t - lastt >= 2 then
    lastt = t
    f:write(string.format("%8.1f pc=%s sr=%s\n", t, tostring(cpu.state["PC"]), tostring(cpu.state["SR"]))); f:flush()
  end
  local c = io.open("cmd.lua", "r")
  if c then
    local src = c:read("a"); c:close()
    if src ~= last then
      last = src
      local ok, err = pcall(load(src))
      f:write("cmd: " .. tostring(ok) .. " " .. tostring(err) .. "\n"); f:flush()
    end
  end
end)
