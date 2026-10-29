--!strict
-- Harmonia (2081100), Leafre. While A True Explorer is in progress she sends
-- the user and its party into a private forest of Manon or Griffey
local advancement = require("lib/job_advancement")

if user:questState(advancement.fourthJobQuest) ~= 1 then
	npc:sayOk("The heroes of Maple World gather here, in Leafre.")
	return
end
local choice = npc:askMenuText("Which guardian will you face?\r\n#L0##bManon#k in Manon's Forest#l\r\n#L1##bGriffey#k in Griffey's Forest#l")
local target = if choice == 0 then advancement.field.manonsForest else advancement.field.griffeysForest
user:createInstance("fourth_job", target, true)