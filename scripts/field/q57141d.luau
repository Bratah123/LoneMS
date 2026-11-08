--!strict
-- Honnou-ji 807050201-807050204, shared by the Sengoku classes: the rescue of Princess Sakuno (57437)
local sengoku = require("lib/sengoku")
local story = require("lib/kanna_story")

if sengoku.isHayato(user.job) then
	sengoku.hayato.honnoujiScene(user, field)
	return
end
if sengoku.isKanna(user.job) then
	story.honnoujiScene(user, field)
end
