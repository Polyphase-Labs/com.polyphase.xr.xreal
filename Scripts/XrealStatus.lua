-- Shows what the head tracking is doing, on the Text widget this is attached to. Handy while
-- setting up, and worth leaving in a debug build.
--
-- Recenter: R on a keyboard, A on a gamepad, or a tap on the phone screen.
--
-- Tick ShowCamera to add a second line for the camera connection. It only reports on the
-- camera; something else (XrealCameraView, or a call to Xreal.StartCamera) has to start it.

XrealStatus = {
    ShowCamera = false,
}

function XrealStatus:GatherProperties()
    return {
        { name = "ShowCamera", type = DatumType.Bool },
    }
end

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

    local line
    if Xreal.IsTracking() then
        local yaw, pitch, roll = Xreal.GetAngles()
        line = string.format(
            "Tracking   yaw %.0f   pitch %.0f   roll %.0f   %d readings/s",
            yaw, pitch, roll, Xreal.GetSampleRate())
    else
        line = Xreal.GetStatus()
    end

    if self.ShowCamera then
        line = line .. "\n" .. string.format(
            "Camera: %s   %d frames/s", Xreal.GetColorCameraStatus(), Xreal.GetColorCameraFrameRate())
        line = line .. "\nRequests: " .. Xreal.GetControlStatus()
    end

    self:SetText(line)
end
