--!strict
-- The Dark Lord's Diary (1058002), Jin's Room (910350221): the diary of Investigating the Jazz Bar (2621)
local dualBlade = require("lib/dual_blade")

local diary = dualBlade.item.darkLordsDiary
if not dualBlade.isStarted(user, dualBlade.quest.jazzBar) or user:hasItem(diary) then
	npc:sayOk("(This diary is rather mysterious... who drew all these unicorns in here?)")
	return
end
if not user:gainItem(diary) then
	npc:sayOk("(You have no room for the diary in your Etc inventory.)")
	return
end
npc:sayOk("(You slip the Dark Lord's Diary under your arm. Ryden will want to read this.)")
