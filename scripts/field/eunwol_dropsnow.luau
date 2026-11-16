--!strict
-- Snowball fields (914050002-914050006) onUserEnter eunwol_dropsnow: a lone Shade enters the snowball copy
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

if user.instanceId ~= maple.kSharedInstance then
	return
end
if shade.isAdvanced(user) and user:questState(shade.quest.snowballs) == shade.kStarted and field.id == shade.field.snowball then
	user:createInstance(maple.event.snowball, shade.field.snowball)
end
user:warp(shade.field.straitIsland)
