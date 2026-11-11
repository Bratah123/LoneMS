--!strict
if require("lib/luminous").isLuminous(user) then
	if user:quest(25515).state == 1 then
		user:message("Empress Cygnus is waiting. Speak to her to discuss the alliance.")
	else
		user:warp(130000000)
	end
end
