--!strict
-- The town portals into the Free Market Entrance and its exit. The return
-- point is QuestEx, so it survives a relog inside the market
local freeMarket = {}

local kEntrance = 910000000
-- Portal out00, the market's exit
local kEntrancePortal = 36
local kFallbackField = 100000000
local kNoForcedReturn = 999999999
-- In no Quest.wz table or script, holds only the return point
local kReturnQuest = 7083

function freeMarket.enter(user: User, portal: Portal?)
	local record = user:quest(kReturnQuest)
	record:setEx("field", tostring(user.fieldId))
	record:setEx("portal", if portal then tostring(portal.id) else "")
	user:warp(kEntrance, kEntrancePortal)
end

function freeMarket.quickMove(user: User, npc: Npc)
	if user.fieldId == kEntrance then
		npc:sayOk("You are already in the #bFree Market Entrance#k.")
	elseif user.instanceId ~= 0 then
		npc:sayOk("You cannot enter the Free Market from here.")
	elseif user.field.returnMap == kEntrance then
		user:warp(kEntrance, kEntrancePortal)
	elseif user.field.forcedReturn > 0 and user.field.forcedReturn ~= kNoForcedReturn then
		npc:sayOk("You cannot enter the Free Market from here.")
	else
		freeMarket.enter(user, nil)
	end
end

function freeMarket.leave(user: User)
	local record = user:quest(kReturnQuest)
	local field = tonumber(record:getEx("field"))
	if field == nil then
		user:warp(kFallbackField)
		return
	end
	user:warp(field :: number, tonumber(record:getEx("portal")))
end

return freeMarket
