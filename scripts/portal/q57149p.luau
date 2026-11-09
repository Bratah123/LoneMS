--!strict
-- Goblin Forest 2 (250010504), portal in01, shared with Hayato: Kanna's way into the Spiritual Wellspring for 57445
local hayatoAdvancement = require("lib/hayato_advancement")
local kannaJob = require("lib/kanna_advancement")

if kannaJob.isHayato(user) and hayatoAdvancement.wellspringPortal(user, portal) then
	return
end
if not kannaJob.isKanna(user) or not kannaJob.isStarted(user, kannaJob.quest.shadowOfChaos) then
	return
end
if not kannaJob.isHunting(user, kannaJob.quest.shadowOfChaos) then
	user:message("The Yokai Sage is gone. Report to Do Gong in Mu Lung Temple.")
	return
end
user:createInstance(kannaJob.event.wellspring, kannaJob.field.spiritualWellspring)
