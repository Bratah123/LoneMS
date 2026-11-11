--!strict
-- Blast Furnace (552000073), on every entry: the Fire Ore reminder of Cracked Core (53239)
local jett = require("lib/jett")

if jett.isStarted(user, jett.quest.crackedCore) and not user:hasItem(jett.item.fireOre, jett.oreCount) then
	user:message(`The heat is overwhelming. Defeat the Furnace Ferrets and collect {jett.oreCount} Fire Ore for Thunderhammer.`)
end
