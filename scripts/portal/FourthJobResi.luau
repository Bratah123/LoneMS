--!strict
-- Leery Corridor (310060221), portal in00: Gelimer's Key Card opens the class's private cave, jail and lab
local resistance = require("lib/resistance")

if not user:hasItem(resistance.item.keyCard) then
	user:message("The entrance is locked. It can only be unlocked by Gelimer.")
	return
end
local row = resistance.classOf(user.job)
if row == nil or user.job ~= row.thirdJob or resistance.isCompleted(user, row.weaponQuest) then
	user:message("The entrance is locked. It can only be unlocked by Gelimer.")
	return
end
user:createInstance(resistance.event.fourthJob, row.cave)
