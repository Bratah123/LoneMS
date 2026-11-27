--!strict
-- Alien Visitors fields (861000050-861000529), out00: a run's stage exit is answered before this script runs
local alienVisitors = require("lib/alien_visitors")

if alienVisitors.runOf(user) ~= nil then
	user:message("The way forward is closed.")
	return
end
user:message("The dimensional crack is closed. Dr. Bing opens it from the Spaceship Crash Site.")
user:warp(alienVisitors.field.hub)
