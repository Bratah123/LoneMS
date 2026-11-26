--!strict
-- Map.wz onUserEnter of Blast Furnace (552000073) and Crimson Sky Dock (240080000)
local dragonRider = require("lib/dragon_rider")
local jett = require("lib/jett")

-- The Fire Ore reminder of Cracked Core (53239)
local kBlastFurnace = 552000073

if field.id == kBlastFurnace then
	if jett.isStarted(user, jett.quest.crackedCore) and not user:hasItem(jett.item.fireOre, jett.oreCount) then
		user:message(`The heat is overwhelming. Defeat the Furnace Ferrets and collect {jett.oreCount} Fire Ore for Thunderhammer.`)
	end
elseif field.id == dragonRider.field.dock and not dragonRider.hasSoaring(user) then
	user:message(dragonRider.noSoaringLine)
end
