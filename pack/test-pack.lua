-- Pack test with no window: waits for the autoboot, logs in as root, runs two commands,
-- shuts down with /etc/shutdown and /etc/syshalt, and saves a screenshot after each stage.
-- Times are emulated seconds, measured at full speed on Windows (login prompt at 40 s).
local steps = {
  {   5, "shot", "00a-minitor" },
  {  22, "shot", "00b-autoboot" },
  {  27, "shot", "00c-kernel" },
  {  40, "shot", "01-login" },
  {  42, "key", "root\r" },
  {  46, "key", "cadmus\r" },
  {  55, "shot", "02-prompt" },
  {  56, "key", "ls /\r" },
  {  62, "key", "cal 12 1988\r" },
  {  70, "shot", "03-commands" },
  {  72, "key", "cd /; /etc/shutdown 0\r" },
  {  80, "shot", "04-question" },
  {  82, "key", "y\r" },
  { 100, "shot", "05-single-user" },
  { 105, "key", "/etc/syshalt\r" },
  { 135, "shot", "06-monitor" },
  { 136, "exit" },
}
local i = 1
test_hook = emu.register_periodic(function()
  local t = manager.machine.time.seconds
  while steps[i] and t >= steps[i][1] do
    local s = steps[i]
    if s[2] == "shot" then
      manager.machine.video:snapshot()
      local f = io.open("gate-times.txt", "a"); f:write(string.format("%6.1f %s\n", t, s[3])); f:close()
    elseif s[2] == "key" then
      manager.machine.natkeyboard:post(s[3])
    elseif s[2] == "exit" then
      manager.machine:exit()
    end
    i = i + 1
  end
end)
