if user.fieldId == 910510410 then
    user:message("The entrance has closed. Find the exit after defeating the henchmen.")
elseif require("lib/mercedes").isMercedes(user) and user:quest(24084).state == 1 then
    user:createInstance("mercedes_audish", 910510410)
else
    user:message("There is no sign of the Flame of Revival here.")
end
