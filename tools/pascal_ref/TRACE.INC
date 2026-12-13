{ Included into the traced copy of MONKEY.INC by tools/pascal_trace. }

var
  trace_Leave: Boolean;                         { set by G: the room must be left }

{ No waiting and no sound in a trace. }
procedure Delay(Ms: Word);
begin
end;

procedure SpeakerSweep(Start, Stop: Word; Step: Integer);
begin
end;

{ Called wherever the original waits for the clock. Place: 0 room, 1 title. }
procedure TraceStep(Place: Byte);
var
  Cmd: Char;
  A, B, C: Integer;
begin
  BlockWrite(StateFile, Place, 1);
  BlockWrite(StateFile, g_objects, SizeOf(g_objects));
  BlockWrite(StateFile, map_ParallaxLayers, SizeOf(map_ParallaxLayers));
  BlockWrite(StateFile, obj_Projectiles, SizeOf(obj_Projectiles));
  BlockWrite(StateFile, game_EntryX, Ofs(game_LastBiosTick) - Ofs(game_EntryX));
  BlockWrite(StateFile, RandSeed, 4);
  BlockWrite(StateFile, Ega.DrawPage, 2);
  BlockWrite(StateFile, snd_Enabled, 1);

  if not Sound.Playing then
    Sound.trace_Notes := 0;

  BlockWrite(StateFile, Sound.trace_Notes, 1);

  trace_Leave := False;
  Kbd.NextUpdate;

  while Kbd.NextCommand(Cmd, A, B, C) do
    case Cmd of
      'G':
        begin
          trace_Leave := True;
          game_Level := A;
          game_EntryX := B;
          game_EntryY := C;
          game_EntryFrame := 1;
          game_EntryMode := 2;
        end;
      'P': Kbd.DumpPage(Ega.ShownPage);
      'S':
        case A of
          1: hud_SetLives(B);
          2:
            begin
              game_Score := B;
              game_ScoreChanged := 1;
            end;
          3: g_objects[B].Hp := C;
          4:
            case B of
              ITEM_RING: hud_AddItem(B, 0, 1);
              ITEM_FIREBALL: hud_AddItem(B, 0, 0);
              ITEM_BOOTS: hud_AddItem(B, 1, 0);
              ITEM_SCROLL: hud_AddItem(B, 2, 0);
              ITEM_KEY: hud_AddItem(B, 1, 1);
              ITEM_MONKEY: hud_AddItem(B, 2, 1);
            end;
          5: lvl_PresentFlags[B] := Boolean(C);
          6: lvl_SpawnRate := B;
          7: p1_InvincibleTimer := B;
          8: p1_SuperJumpTimer := B;
        end;
      'E':
        begin
          System.Close(StateFile);
          System.Close(PixFile);
          Sound.Stop;
          Sound.Uninstall;
          Halt(0);
        end;
    end;
end;
