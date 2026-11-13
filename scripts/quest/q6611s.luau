--!strict
-- Teaching Hybrid Logic Link Skill (6611), start script, Maple Mailbox (9010023): it starts and ends at once, then the notice
local xenon = require("lib/xenon")

if quest.state == xenon.kNotStarted and not quest:start() then
	return
end
if quest.state == xenon.kStarted and not quest:complete() then
	return
end
npc:sayOk(`#b#q{xenon.skill.hybridLogic}##k is the Xenon's Link Skill: #e"Activates your Hybrid Logic routines to permanently increase all stats."#n You learned it with your path, so there is nothing more to do.`)
