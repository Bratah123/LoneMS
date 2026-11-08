--!strict
-- Map.wz onUserEnter explorationPoint (town fields such as Henesys)
local zero = require("lib/zero")

if user.job == 0 and field.town then
	log(`{user.name} explored {field.name}`)
end

if field.id == zero.field.henesys and zero.isZero(user) and not zero.skipTalkShown(user) then
	zero.storySkipTalk(user, user:speaker(zero.npc.mapleAdministrator))
end
