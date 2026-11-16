--!strict
-- Teaching Link (6607), start script, Maple Mailbox (9010023): it starts and ends at once, then the notice
local advancement = require("lib/mihile_advancement")
local mihile = require("lib/mihile")

if quest.state == mihile.kNotStarted and not quest:start() then
	return
end
if quest.state == mihile.kStarted and not quest:complete() then
	return
end
npc:sayOk(`#b#q{advancement.skill.knightsWatch}##k is Mihile's Link Skill: #e"Receives protection from the light which keeps you from being pushed back by enemy's attacks for a set time."#n You learned it with your path, so there is nothing more to do.`)
