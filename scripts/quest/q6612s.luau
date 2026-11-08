--!strict
-- Teaching Wild Rage Link Skill (6612), start script, Maple Mailbox (9010023): it starts and ends at once, then the notice
local demon = require("lib/demon")

if quest.state == demon.kNotStarted and not quest:start() then
	return
end
if quest.state == demon.kStarted and not quest:complete() then
	return
end
npc:sayOk(`#b#q{demon.skill.wildRage}##k is the Demon Avenger's Link Skill: #e"Your rage increases your damage output."#n You learned it with your path, so there is nothing more to do.`)
