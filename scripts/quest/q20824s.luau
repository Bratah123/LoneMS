--!strict
-- Knight's Cavalier (20824) start, Kimu (1102101) in the Forest of Beginnings (130030101): the Feathered Noblesse Hat
local tutorial = require("lib/cygnus_tutorial")

local hat = tutorial.item.featheredNoblesseHat

npc:sayNext("I like to give all the new recruits a little gift when they come to Ereve. It's important that the recruits look up to snuff, you know?")
local holdsHat = user:hasItem(hat) or user:isWearing(hat)
if not holdsHat and not user:canHold(hat) then
	npc:sayOk("Your Equip inventory is full! Make some room, then come back for your hat.")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
if not holdsHat then
	user:gainItem(hat)
end
tutorial.showGuide(user, tutorial.guide.equipHat)
npc:sayOk("Hit the #bI key#k to open up your inventory when we're done talking. Double-click on that hat I gave you!")
