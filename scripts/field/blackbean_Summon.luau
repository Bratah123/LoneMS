--!strict
-- The fight runs only in the private copy Agent Buttons opens
local blackBean = require("lib/black_bean")

if user.instanceId == 0 then
	user:message("Talk to Agent Buttons on Gold Beach Resort to fight Black Bean.")
	user:warp(blackBean.field.goldBeach)
end
