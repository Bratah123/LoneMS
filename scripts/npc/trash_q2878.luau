--!strict
-- Knocked Trash Can (1052108), Hut in the Swamp: the document of 2620 and the search of JM's quest 2878
local dualBlade = require("lib/dual_blade")

local document = dualBlade.item.secretDocument
if dualBlade.isStarted(user, dualBlade.quest.hutInTheSwamp) and not user:hasItem(document) then
	if not user:gainItem(document) then
		npc:sayOk("(There is a document in the trash, but you have no room for it in your Etc inventory.)")
		return
	end
	npc:sayOk("(You dig through the dirt and pull out a crumpled document. It looks important.)")
	return
end
local examine = user:quest(dualBlade.quest.trashCan)
if examine.state == dualBlade.kStarted and examine.record ~= dualBlade.trashCanChecked then
	examine:setRecord(dualBlade.trashCanChecked)
	npc:sayOk("(You search the trash can thoroughly. Something has been rummaging through it...)")
	return
end
npc:sayOk("(A trash can that has been knocked down. Contains a piece of paper or two mixed with dirt.)")
