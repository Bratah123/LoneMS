--!strict
-- Mirror Cave (140030000), portal in00: the Mirror of Desire opens 21201's or 21302's vision
local aran = require("lib/aran")
local aranJob = require("lib/aran_advancement")

local record = user:quest(aran.quest.mirrorCaveRecord)
if aran.isStarted(user, aran.quest.mirrorOfDesire) and not aran.isCompleted(user, aran.quest.ultimateWeapon) then
	record:setRecord(aran.mirrorCaveBlacksmith)
	user:createInstance(aranJob.event.mirrorCave, aran.field.blacksmithsShop)
end
if aran.isStarted(user, aran.quest.makingRedJade) and not user:hasItem(aran.item.redJade) then
	record:setRecord(aran.mirrorCaveCliff)
	user:createInstance(aranJob.event.cliff, aran.field.razorSharpCliff)
end
user:message("The Mirror of Desire shows nothing but your own reflection.")
