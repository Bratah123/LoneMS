--!strict
-- Spiegelette (9071007) on every Extreme field: shows the boss once the party has defeated enough monsters
local monsterPark = require("lib/monster_park")

local alreadySummoned = "The boss is already out. Go get it!"
local notHere = "Come into my field first, then I'll show you a boss."

local function killsLeftLine(left: number): string
	local monsters = if left == 1 then "monster" else "monsters"
	return `Defeat #b{left}#k more {monsters} and I'll show you a boss!`
end

local progress = user:monsterParkExtremeProgress()
if progress == nil then
	npc:sayOk(monsterPark.text.bossGreeting)
	return
end
if progress.summoned then
	npc:sayOk(alreadySummoned)
	return
end
if progress.kills < progress.goal then
	npc:sayOk(killsLeftLine(progress.goal - progress.kills))
	return
end
if not npc:askYesNo("Not bad! You've earned it. Ready to meet my boss?") then
	return
end
local result = user:monsterParkSummonBoss()
if result == "ok" then
	npc:sayOk("Here it comes! Show it what you've got!")
elseif result == "summoned" then
	npc:sayOk(alreadySummoned)
elseif result == "notReady" then
	local now = user:monsterParkExtremeProgress()
	npc:sayOk(if now ~= nil then killsLeftLine(math.max(now.goal - now.kills, 1)) else notHere)
else
	npc:sayOk(notHere)
end
