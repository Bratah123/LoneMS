--!strict
-- Honnou-ji Temple Plaza (807050502), portal in00, shared with Hayato: Kanna's way into the temple, to Takigawa (57456)
local hayatoAdvancement = require("lib/hayato_advancement")
local kannaJob = require("lib/kanna_advancement")

local quest = kannaJob.quest

if kannaJob.isHayato(user) and hayatoAdvancement.templePlazaPortal(user, portal) then
	return
end
if not kannaJob.isKanna(user) then
	return
end
if kannaJob.isStarted(user, quest.demonsLair3) then
	if kannaJob.isHunting(user, quest.demonsLair3) then
		kannaJob.enterLate(user, kannaJob.field.temple)
		return
	end
	kannaJob.enterLate(user, kannaJob.field.templeAftermath)
	return
end
if kannaJob.isCompleted(user, quest.demonsLair3) then
	user:message("Honnou-ji Temple is quiet now. Takigawa Kazumasu has fallen.")
	return
end
user:message("The temple doors are sealed. Defeat the Oda Samurai Captains first.")
