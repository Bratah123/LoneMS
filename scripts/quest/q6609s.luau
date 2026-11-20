--!strict
-- Iron Will teaching quest (6609), Maple Mailbox
local maple = require("lib/kaiser_maple")
local linkSkill = require("lib/link_skill")

linkSkill.teach(npc, quest, `#q{maple.skill.ironWill}#`)
