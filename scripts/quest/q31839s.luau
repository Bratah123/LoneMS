--!strict
-- [Dimension Invasion] Hilla's Dignity (31839), start script: the medal 1142527 is held, so the quest completes
local kNotStarted = 0
local kStarted = 1

if quest.state == kNotStarted and not quest:start() then
	return
end
if quest.state == kStarted then
	quest:complete()
end
