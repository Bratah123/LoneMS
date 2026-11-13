--!strict
-- The Supply System (23606), start script, Roo-D (2159380): autoStart after the tutorial, started and completed here with Supply Surplus
local xenon = require("lib/xenon")
local advancement = require("lib/xenon_advancement")

advancement.supplySystem(npc:speaker(xenon.npc.rooDLab), user, quest)
