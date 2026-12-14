using System;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

// Append a native poll to the enabled branch of GameInput.GatherPCInput.
// The existing LateUpdate and property getters own button edges.
class PatchInput
{
    internal static void Main(string[] args)
    {
        var module = ModuleDefinition.ReadModule(args[0], new ReaderParameters { InMemory = true });
        var game = module.GetType("GameInput");
        var method = game.Methods.Single(m => m.Name == "GatherPCInput");
        var end = method.Body.Instructions.Last();
        if (end.OpCode != OpCodes.Ret || end.Offset != 0x467)
            throw new InvalidOperationException("Unexpected GameInput layout");

        var plugin = module.ModuleReferences.First(m => m.Name == "OculusPlugin");
        var poll = new MethodDefinition("FrameRead",
            MethodAttributes.Private | MethodAttributes.Static | MethodAttributes.PInvokeImpl,
            module.TypeSystem.Int32);
        poll.PInvokeInfo = new PInvokeInfo(PInvokeAttributes.CallConvCdecl, "FrameRead", plugin);
        poll.ImplAttributes = MethodImplAttributes.PreserveSig;
        game.Methods.Add(poll);

        var il = method.Body.GetILProcessor();
        var mask = new VariableDefinition(module.TypeSystem.Int32);
        method.Body.Variables.Add(mask);

        // Steam can also send View and B through the virtual pad. Save
        // both for FrameRead so a hold can't trigger Back early and
        // dismissing pause can't also deploy the parachute.
        var padB = new VariableDefinition(module.TypeSystem.Boolean);
        method.Body.Variables.Add(padB);
        var chute = method.Body.Instructions.Single(i => i.Offset == 0x2af);
        var padBack = new VariableDefinition(module.TypeSystem.Boolean);
        method.Body.Variables.Add(padBack);
        var back = method.Body.Instructions.Single(i => i.Offset == 0x35d);
        var view = method.Body.Instructions.Single(i => i.Offset == 0x3df);
        var bumper = method.Body.Instructions.Single(i => i.Offset == 0x458);
        if (chute.OpCode != OpCodes.Brtrue || back.OpCode != OpCodes.Brtrue || view.OpCode != OpCodes.Br_S ||
            ((MethodReference)bumper.Operand).Name != "get_LeftBumper")
            throw new InvalidOperationException("Unexpected gamepad layout");
        il.Replace(chute, il.Create(OpCodes.Stloc, padB));
        il.Replace(back, il.Create(OpCodes.Stloc, padBack));
        // Replays also check InControl's separate View control.
        il.InsertBefore(view, il.Create(OpCodes.Ldloc, padBack));
        il.InsertBefore(view, il.Create(OpCodes.Or));
        il.InsertBefore(view, il.Create(OpCodes.Stloc, padBack));
        il.InsertBefore(view, il.Create(OpCodes.Ldc_I4_0));

        // Drop the left bumper reset. ResetInputs clears the flag each frame.
        while (end.Previous.Offset >= 0x452) il.Remove(end.Previous);
        il.Remove(end);
        foreach (var name in new[] { "horizontal", "vertical", "mouseDeltaX", "mouseDeltaY" })
        {
            poll.Parameters.Add(new ParameterDefinition(new ByReferenceType(module.TypeSystem.Single)));
            il.Emit(OpCodes.Ldarg_0);
            il.Emit(OpCodes.Ldflda, game.Fields.Single(f => f.Name == name));
        }
        poll.Parameters.Add(new ParameterDefinition(module.TypeSystem.Int32));
        il.Emit(OpCodes.Call, module.GetType("Utilities").Methods.Single(m => m.Name == "get_IsMainMenu"));
        poll.Parameters.Add(new ParameterDefinition(module.TypeSystem.Int32));
        il.Emit(OpCodes.Ldloc, padBack);
        poll.Parameters.Add(new ParameterDefinition(module.TypeSystem.Int32));
        il.Emit(OpCodes.Ldloc, padB);
        il.Emit(OpCodes.Call, poll);
        il.Emit(OpCodes.Stloc, mask);
        string[] fields = { "mouseDown", "parachute", "espresso", "graffiti", "thumbsUp",
                            "flipOff", "resetorientation", "playSelectedLevelButton", "escape" };
        for (int i = 0; i < fields.Length; i++)
        {
            var next = Instruction.Create(OpCodes.Nop);
            il.Emit(OpCodes.Ldloc, mask);
            il.Emit(OpCodes.Ldc_I4, 1 << i);
            il.Emit(OpCodes.And);
            il.Emit(OpCodes.Brfalse_S, next);
            il.Emit(OpCodes.Ldarg_0);
            il.Emit(OpCodes.Ldc_I4_1);
            il.Emit(OpCodes.Stfld, game.Fields.Single(f => f.Name == fields[i]));
            il.Append(next);
        }
        il.Emit(OpCodes.Ret);
        module.Write(args[1]);
    }
}
