--!strict
-- Training Room Entrance (310010010), portal deck_enter: the Hangar where the Black Wing Spy (23238) hides
local demon = require("lib/demon")

if not demon.isSlayer(user) or not demon.isStarted(user, demon.quest.blackWingSpy) then
	user:message("The Hangar door is locked.")
	return
end
user:createInstance(demon.event.spy, demon.field.trainingRoomStorage)
