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

local function saveReturn(user: User, field: number, portal: Portal?)
	local record = user:quest(kReturnQuest)
	record:setEx("field", tostring(field))
	record:setEx("portal", if portal then tostring(portal.id) else "")
end

function freeMarket.enter(user: User, portal: Portal?)
	saveReturn(user, user.fieldId, portal)
	user:warp(kEntrance, kEntrancePortal)
end

function freeMarket.quickMove(user: User, npc: Npc)
	local forcedReturn = user.field.forcedReturn
	if user.fieldId == kEntrance then
		npc:sayOk("You are already in the #bFree Market Entrance#k.")
	elseif user.instanceId ~= 0 then
		npc:sayOk("You cannot enter the Free Market from an instance.")
	elseif user.field.returnMap == kEntrance then
		user:warp(kEntrance, kEntrancePortal)
	elseif forcedReturn > 0 and forcedReturn ~= kNoForcedReturn then
		saveReturn(user, forcedReturn, nil)
		user:warp(kEntrance, kEntrancePortal)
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
