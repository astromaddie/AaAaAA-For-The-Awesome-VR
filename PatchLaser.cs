using System;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

class PatchLaser
{
    internal static void Main(string[] args)
    {
        var module = ModuleDefinition.ReadModule(args[0], new ReaderParameters { InMemory = true });
        var laser = ModuleDefinition.ReadModule(args[1], new ReaderParameters { InMemory = true }).GetType("FrameLaser");
        var body = module.GetType("GameInput").Methods.Single(x => x.Name == "GatherPCInput").Body;
        var poll = body.Instructions.Single(x => x.Operand is MethodReference &&
            ((MethodReference)x.Operand).Name == "FrameRead");
        if (poll.Next.OpCode != OpCodes.Stloc)
            throw new InvalidOperationException("Unexpected FrameRead hook");
        var context = body.Instructions.Last(i => i.OpCode == OpCodes.Call &&
            ((MethodReference)i.Operand).Name == "get_IsMainMenu");
        context.Operand = module.ImportReference(laser.Methods.Single(x => x.Name == "InputContext"));
        var il = body.GetILProcessor();
        il.InsertAfter(poll, il.Create(OpCodes.Call,
            module.ImportReference(laser.Methods.Single(x => x.Name == "Point"))));

        // Preserve branches to the first instruction after the optional cursor reset.
        var cursor = module.GetType("Cursor");
        body = cursor.Methods.Single(x => x.Name == "Update").Body;
        var start = body.Instructions.Single(x => x.Offset == 0xfa);
        if (start.OpCode != OpCodes.Ldarg_0 || start.Next.Operand != cursor.Fields.Single(x => x.Name == "gui"))
            throw new InvalidOperationException("Unexpected Cursor.Update layout");
        il = body.GetILProcessor();
        var next = start.Next;
        il.InsertBefore(next, il.Create(OpCodes.Ldflda, cursor.Fields.Single(x => x.Name == "mousePosition")));
        il.InsertBefore(next, il.Create(OpCodes.Call,
            module.ImportReference(laser.Methods.Single(x => x.Name == "Apply"))));
        il.InsertBefore(next, il.Create(OpCodes.Ldarg_0));
        // Pitching the tracking parent turns real yaw into roll during a dive.
        // Set only the default so the game's -fallangle option still works.
        var init = module.GetType("OculusGameSettings").Methods.Single(x => x.Name == ".cctor");
        var pitch = init.Body.Instructions.First();
        if (pitch.OpCode != OpCodes.Ldc_R4 || (float)pitch.Operand != 45f ||
            pitch.Next.OpCode != OpCodes.Stsfld || ((FieldReference)pitch.Next.Operand).Name != "FALL_ROTATION")
            throw new InvalidOperationException("Unexpected dive camera layout");
        pitch.Operand = 60f;

        var anchors = module.GetType("OVRCameraRig").Methods.Single(x => x.Name == "UpdateAnchors").Body;
        var end = anchors.Instructions.Last();
        if (end.Offset != 0x9a || end.OpCode != OpCodes.Ret)
            throw new InvalidOperationException("Unexpected eye anchor layout");
        il = anchors.GetILProcessor();
        il.InsertBefore(end, il.Create(OpCodes.Ldarg_0));
        il.InsertBefore(end, il.Create(OpCodes.Call,
            module.ImportReference(laser.Methods.Single(x => x.Name == "AlignDive"))));
        module.Write(args[2]);
    }
}
