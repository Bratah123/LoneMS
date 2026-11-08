--!strict
-- Secret Place (807051100), Fact or Fiction (57433): the Oda Onmyouji and the Black Wings Ninja, once per copy
local kanna = require("lib/kanna")

-- On the floor at y 274, from x -450 to 630; the user enters at x -324
local onmyoujiX = { 0, 120, 240, 360, 480 }
local ninjaX = 580
local spawnY = 270

if not kanna.isKanna(user) or not kanna.isStarted(user, kanna.quest.factOrFiction) then
	return
end
kanna.enterSolo(user, field.id, kanna.event.secretPlace)
if field:mobCount() > 0 then
	return
end
for _, x in onmyoujiX do
	field:spawnMobs(kanna.mob.odaOnmyouji, x, spawnY)
end
field:spawnMobs(kanna.mob.blackWingsNinja, ninjaX, spawnY)
user:progressMessage("Defeat the Oda Onmyouji and the Black Wings Ninja.")
