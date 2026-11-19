--!strict
local evolution = require("lib/evolving_system")

if not evolution.isRun(user) or not quest:canComplete() or not evolution.claimWarmUpReward(user) then
	return
end
if quest:complete() then
	local coreId = math.random(3601200, 3601204)
	user:quest(1808):setEx("reward", tostring(coreId))
	evolution.claimWarmUpReward(user)
	user:message("Link 1 warm-up complete.")
end
