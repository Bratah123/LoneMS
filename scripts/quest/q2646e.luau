--!strict
-- The Explorer Book and A Maple Leaf (2646), end script: the Explorer Book
local dualBlade = require("lib/dual_blade")

local athena = npc:speaker(dualBlade.npc.athenaPierce)
local book = dualBlade.item.explorerBook
if not user:hasItem(book) and not user:canHold(book) then
	athena:sayOk("Make room in your Etc inventory first.")
	return
end
if not quest:complete() then
	return
end
if not user:hasItem(book) then
	user:gainItem(book)
end
athena:sayOk("Here is your #bExplorer Book#k. And look, a familiar Maple Leaf followed you all the way from Maple Island. Keep it safe inside the book.")
