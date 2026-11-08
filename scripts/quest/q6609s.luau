--!strict
-- Teaching Iron Will Link (6609), start script, Maple Mailbox (9010023): it starts and ends at once, then the notice
local kaiser = require("lib/kaiser")
local maple = require("lib/kaiser_maple")

if quest.state == kaiser.kNotStarted and not quest:start() then
	return
end
if quest.state == kaiser.kStarted and not quest:complete() then
	return
end
npc:sayOk(`#b#q{maple.skill.ironWill}##k is the Kaiser's Link Skill: #e"Kaiser obtains more HP through will of steel."#n You learned it with your path, so there is nothing more to do.`)
