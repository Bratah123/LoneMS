--!strict
-- east00_866103000 (866103000), portal east00: the tutorial's way on
local scene = require("lib/beast_tamer_tutorial_scene")
local tutorial = require("lib/beast_tamer_tutorial")

local freed = user:questEx(tutorial.quest.saveCat1, "react1") == tutorial.key.done
scene.leave(user, user.fieldId, if freed then "Arby is free. Talk to Arby first!" else "Get Arby out of that trap first!")
