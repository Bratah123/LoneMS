--!strict
local internetCafe = 193000000
local monkeyForest = 191000000

if user.fieldId == internetCafe and npc:askYesNo("Enter the Monkey Forest?") then
	user:warp(monkeyForest, "sp")
end
