--!strict
-- Perion Warning Post (1022110), North Rocky Mountain: Maintaining Warning Signs (22530) reads all five
local story = require("lib/evan_story")

local signsRead = user:quest(story.quest.signsRead)
local signKey = tostring(user.fieldId)

if not story.isStarted(user, story.quest.warningSigns) or table.find(story.warningSignFields, user.fieldId) == nil then
	npc:sayOk("#b(The sign warns travelers about the monsters in this area.)#k")
	return
end
if signsRead:getEx(signKey) == "1" then
	npc:sayOk("#b(You already fixed the information on this sign.)#k")
	return
end
local count = math.min((tonumber(signsRead.record) or 0) + 1, #story.warningSignFields)
signsRead:setEx(signKey, "1")
signsRead:setRecord(tostring(count))
if count < #story.warningSignFields then
	npc:sayOk(`#b(You fixed the monster information on the sign. {count} of {#story.warningSignFields} signs are up to date.)#k`)
	return
end
npc:sayOk(`#b(You fixed the monster information on the last sign. Report back to #p1022007#.)#k`)
