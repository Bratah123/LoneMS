--!strict
-- Honnou-ji Southern Gates (807050500), portal in00, shared with Hayato: Kanna's charge into The Demon's Lair 1-3
local hayatoAdvancement = require("lib/hayato_advancement")
local kannaJob = require("lib/kanna_advancement")

local quest = kannaJob.quest

if kannaJob.isHayato(user) and hayatoAdvancement.southernGatesPortal(user, portal) then
	return
end
if not kannaJob.isKanna(user) then
	return
end
if kannaJob.isStarted(user, quest.demonsLair1)
	or (kannaJob.isCompleted(user, quest.demonsLair1) and not kannaJob.isCompleted(user, quest.demonsLair3)) then
	kannaJob.enterLate(user, kannaJob.field.southernGrounds)
	return
end
user:message("The gates of Honnou-ji are barred. Speak with Takeda Shingen first.")
