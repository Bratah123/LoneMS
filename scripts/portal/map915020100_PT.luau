--!strict
-- Ariant Secret Storage Room entrance (915020100), portal in00: the Shade breaks the lock
local shade = require("lib/shade")

local state = user:questState(shade.quest.ariantVault)
if not shade.isAdvanced(user) or state == shade.kNotStarted then
	user:message("The door is locked tight.")
	return
end
if state == shade.kStarted then
	user:message("You broke the lock on the storage room door.")
end
user:warp(shade.field.ariantRoom)
