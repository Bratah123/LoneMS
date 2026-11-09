--!strict
-- Momijigahara 2 (807020100), portal north00, shared by the Sengoku classes: the Honnou-ji Eastern Wall
local kanna = require("lib/kanna")
local kannaJob = require("lib/kanna_advancement")
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")

if sengoku.isHayato(user.job) and hayatoStory.enterHonnouji(user, portal) then
	return
end
if kannaJob.honnoujiTarget(user) ~= nil then
	kannaJob.enterHonnouji(user)
	return
end
if kanna.isKanna(user) and not kanna.isCompleted(user, kanna.quest.honnoujiInfiltration2) then
	if user:questState(kanna.quest.honnoujiInfiltration1) == kanna.kNotStarted then
		user:message("Honnou-ji is heavily guarded. You can't get in without a plan.")
		return
	end
	user:createInstance(kanna.event.honnouji, sengoku.field.honnoujiEasternWall)
end
user:warp(sengoku.field.honnoujiEasternWall)
