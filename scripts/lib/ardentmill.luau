--!strict
-- The town portals into Ardentmill and its exit. The return point is
-- QuestEx, so it survives a relog inside Ardentmill
local ardentmill = {}

local kArdentmill = 910001000
local kArdentmillPortal = "st00"
local kFallbackField = 100000000
local kFallbackPortal = "profession"
-- In no Quest.wz table, holds only the return point
local kReturnQuest = 7082

function ardentmill.enter(user: User, portal: Portal)
	local record = user:quest(kReturnQuest)
	record:setEx("field", tostring(user.fieldId))
	record:setEx("portal", tostring(portal.id))
	user:warp(kArdentmill, kArdentmillPortal)
end

function ardentmill.leave(user: User)
	local record = user:quest(kReturnQuest)
	local field = tonumber(record:getEx("field"))
	if field == nil then
		user:warp(kFallbackField, kFallbackPortal)
		return
	end
	user:warp(field :: number, tonumber(record:getEx("portal")))
end

return ardentmill
