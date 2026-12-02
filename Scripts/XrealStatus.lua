-- Shows what the head tracking is doing, on the Text widget this is attached to. Handy while
-- setting up, and worth leaving in a debug build.
--
-- Recenter: R on a keyboard, A on a gamepad, or a tap on the phone screen.

XrealStatus = {}

function XrealStatus:Start()
    self.wasTouching = false
    self:SetText("Starting")
end

function XrealStatus:Tick(deltaTime)
    if Xreal == nil then
        self:SetText("The XREAL addon is not loaded")
        return
    end

    local touching = Input.IsTouchDown(0)
    local tapped = touching and not self.wasTouching
    self.wasTouching = touching

    if tapped or Input.IsKeyJustDown(Key.R) or Input.IsGamepadPressed(Gamepad.A) then
        Xreal.Recenter()
    end

    if Xreal.IsTracking() then
        local yaw, pitch, roll = Xreal.GetAngles()
        self:SetText(string.format(
            "Tracking   yaw %.0f   pitch %.0f   roll %.0f   %d readings/s",
            yaw, pitch, roll, Xreal.GetSampleRate()))
    else
        self:SetText(Xreal.GetStatus())
    end
end
