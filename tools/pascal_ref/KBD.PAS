unit Kbd;
{ Stand-in for the game's keyboard unit, used only by tools/pascal_trace: keys come from SCRIPT.TXT, not from the
  keyboard. The ring and KeyDown behave as in the original. Script format: see tests/traces/README.md. }
{$S-}
interface

(*SCAN TABLES*)
var
  KeyDown: array[1..83] of Boolean;
  StateFile, PixFile: file;

function KeyPressed: Boolean;
procedure Flush;
{ Where the original waits for a key, this dumps the shown page and answers at once. }
function ReadScan: Byte;
procedure Uninstall;
{ Starts the next update. }
procedure NextUpdate;
{ Takes the next command of this update that the main program must carry out. }
function NextCommand(var Cmd: Char; var A, B, C: Integer): Boolean;
procedure DumpPage(Page: Byte);

implementation

uses Ega;

const
  NoBufferSet: set of Byte = [29, 42, 54, 56, 58, 69, 70];

var
  Ring: array[1..16] of Byte;
  RingRead, RingWrite: Byte;
  Waits: array[0..63] of Byte;                  { answers to key waits }
  WaitRead, WaitWrite: Byte;
  Script: Text;
  Update, NextAt: Word;
  NextCmd: Char;
  Arg: array[1..3] of Integer;
  HaveNext: Boolean;
  Buf: array[0..7999] of Byte;

procedure Fetch;
var
  I: Byte;
begin
  HaveNext := not SeekEof(Script);

  if HaveNext then
  begin
    Read(Script, NextAt);
    Read(Script, NextCmd);                      { the space }
    Read(Script, NextCmd);

    for I := 1 to 3 do
      if SeekEoln(Script) then
        Arg[I] := 0
      else
        Read(Script, Arg[I]);
  end;
end;

procedure Press(Scan: Byte);
begin
  KeyDown[Scan] := True;

  if not (Scan in NoBufferSet) then
  begin
    Ring[RingWrite] := Scan;
    Inc(RingWrite);

    if RingWrite > 16 then
      RingWrite := 1;

    if RingWrite = RingRead then
    begin
      Inc(RingRead);

      if RingRead > 16 then
        RingRead := 1;
    end;
  end;
end;

function KeyPressed: Boolean;
begin
  KeyPressed := RingWrite <> RingRead;
end;

procedure Flush;
begin
  RingWrite := RingRead;
end;

function ReadScan: Byte;
begin
  if RingWrite <> RingRead then
  begin
    ReadScan := Ring[RingRead];
    Inc(RingRead);

    if RingRead > 16 then
      RingRead := 1;
  end
  else
  begin
    DumpPage(Ega.ShownPage);

    if WaitRead <> WaitWrite then
    begin
      ReadScan := Waits[WaitRead];
      WaitRead := (WaitRead + 1) mod 64;
    end
    else
      ReadScan := 28;
  end;
end;

procedure Uninstall;
begin
end;

procedure NextUpdate;
begin
  Inc(Update);
end;

function NextCommand(var Cmd: Char; var A, B, C: Integer): Boolean;
begin
  NextCommand := False;

  while HaveNext and (NextAt = Update) do
  begin
    Cmd := NextCmd;
    A := Arg[1];
    B := Arg[2];
    C := Arg[3];
    Fetch;

    case Cmd of
      'D': Press(A);
      'U': KeyDown[A] := False;
      'W':
        begin
          Waits[WaitWrite] := A;
          WaitWrite := (WaitWrite + 1) mod 64;
        end;
    else
      begin
        NextCommand := True;
        Exit;
      end;
    end;
  end;
end;

procedure DumpPage(Page: Byte);
var
  Plane: Byte;
begin
  for Plane := 0 to 3 do
  begin
    Port[$3CE] := 4;
    Port[$3CF] := Plane;
    Move(Mem[$A000:Word(Page) * $2000], Buf, 8000);
    BlockWrite(PixFile, Buf, 8000);
  end;

  Port[$3CE] := 4;
  Port[$3CF] := 0;
end;

begin
  FillChar(KeyDown, SizeOf(KeyDown), 0);
  RingRead := 1;
  RingWrite := 1;
  WaitRead := 0;
  WaitWrite := 0;
  Update := 0;
  Assign(Script, 'SCRIPT.TXT');
  Reset(Script);
  ReadLn(Script, RandSeed);
  Assign(StateFile, 'STATE.BIN');
  Rewrite(StateFile, 1);
  Assign(PixFile, 'PIX.BIN');
  Rewrite(PixFile, 1);
  Fetch;
end.
