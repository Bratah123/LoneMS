--!strict
-- Honnou-ji Southern Grounds (807050501), portal in00, shared with Hayato: Kanna's way on to the Temple Plaza (57455)
local hayatoAdvancement = require("lib/hayato_advancement")
local kannaJob = require("lib/kanna_advancement")

local quest = kannaJob.quest

if kannaJob.isHayato(user) and hayatoAdvancement.southernGroundsPortal(user, portal) then
	return
end
if not kannaJob.isKanna(user) then
	return
end
if kannaJob.isCompleted(user, quest.demonsLair1) and not kannaJob.isCompleted(user, quest.demonsLair3) then
	kannaJob.enterLate(user, kannaJob.field.templePlaza)
	return
end
user:message("The Oda Samurai still hold the grounds. Clear the way first.")
