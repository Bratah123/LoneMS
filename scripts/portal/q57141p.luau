--!strict
-- Honnou-ji Eastern Wall (807050200 west00, 807050204 out00), shared by the Sengoku classes: the rescue run
local kanna = require("lib/kanna")
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")

if sengoku.isHayato(user.job) and hayatoStory.honnoujiPortal(user, portal) then
	return
end
if portal.field.id == sengoku.field.honnoujiEasternWallEscape then
	user:warp(sengoku.field.honnoujiEasternWall)
end
local quest = user:quest(kanna.quest.honnoujiInfiltration2)
if not kanna.isKanna(user) or user.instanceId == kanna.kSharedInstance then
	user:message("The wall is too high to climb here.")
	return
end
if quest.state ~= kanna.kStarted then
	user:message("Talk to Kanetsugu before you climb the wall.")
	return
end
if quest.record == kanna.sakunoRescued then
	user:message("The princess is safe. Report to Kanetsugu.")
	return
end
user:warp(sengoku.field.honnoujiEasternWallExterior)
