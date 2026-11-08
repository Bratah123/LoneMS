--!strict
-- The town portals into the Free Market Entrance and its exit. The return
-- point is QuestEx, so it survives a relog inside the market
local freeMarket = {}

local kEntrance = 910000000
-- Portal out00, the market's exit
local kEntrancePortal = 36
local kFallbackField = 100000000
-- In no Quest.wz table or script, holds only the return point
local kReturnQuest = 7083

function freeMarket.enter(user: User, portal: Portal)
	local record = user:quest(kReturnQuest)
	record:setEx("field", tostring(user.fieldId))
	record:setEx("portal", tostring(portal.id))
	user:warp(kEntrance, kEntrancePortal)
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
