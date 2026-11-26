--!strict
-- [Dimension Invasion] Magnus's Pride (31840), start script: the medal 1142528 is held, so the quest completes
local kNotStarted = 0
local kStarted = 1

if quest.state == kNotStarted and not quest:start() then
	return
end
if quest.state == kStarted then
	quest:complete()
end
