import subprocess
from pathlib import Path
CASES = [
    (["T:HELLO", "E:"], [], ["HELLO"]),
    (["C:A=99+2", "T:#A", "C:A=3-9", "T:#A", "C:A=12*12",
      "T:#A", "C:A=25/4", "T:#A", "E:"], [], ["01", "94", "44", "06"]),
    (["Z:A", "B:A", "B:A", "T:#A", "E:"], [], ["02"]),
    (["C:A=5", "X:A>4", "Y:T:YES", "N:T:NO", "E:"], [], ["YES"]),
    (["A:", "M:YES,Y", "Y:T:OK", "N:T:NO", "E:"], ["YES"], ["OK"]),
    (["A:", "M:YES,Y", "Y:T:OK", "N:T:NO", "E:"], ["yes"], ["NO"]),
    (["J:A", "T:SKIP", "%A:T:OK", "E:"], [], ["OK"]),
    (["U:A", "T:BACK", "E:", "%A:T:SUB", "R:"], [], ["SUB", "BACK"]),
    (["A:#A", "T:#A", "E:"], ["24"], ["24"]),
    (["C:A=1/0", "E:"], [], ["[PILOT ERROR] Line 1: DIVISION BY ZERO"]),
    (["R:"], [], ["[PILOT ERROR] Line 1: return without matching U:"]),
    (["A:$A", "A:$Z", "T:$A/$Z", "E:"], ["HELLO", "WORLD"], ["HELLO/WORLD"]),
    (["A:$A", "T:$A", "E:"], ["12345678901234567890"], ["12345678901234"]),
    (["A:$A", "A:#A", "T:$A/#A", "E:"], ["HELLO", "24"], ["HELLO/24"]),
    (["Q:99", "T:#Z", "Q:99", "T:#Z", "Q:01", "T:#Z", "E:"], [], ["64", "75", "00"]),
    (["A:", "A:#A", "M:YES", "Y:T:OK", "N:T:NO", "E:"], ["YES", "24"], ["OK"]),
    (["Q:00", "E:"], [], ["[PILOT ERROR] Line 1: expected Q:01 through Q:99"]),
    (["t:vega test", "T:VEGA TEST", "e:"], [], ["vega test", "VEGA TEST"]),
    (["c:a=2", "b:a", "t:Counter #a", "e:"], [], ["Counter 03"]),
    (["u:a", "t:Back", "e:", "%A:t:Sub", "r:"], [], ["Sub", "Back"]),
    (["j:B", "t:skip", "%b:t:Found", "e:"], [], ["Found"]),
    (["a:$a", "t:$a", "e:"], ["MiXeD"], ["MiXeD"]),
    (["a:", "m:Yes", "y:t:Matched", "n:t:Not matched"], ["yes"], ["Not matched"]),
    (["c:a=1", "x:a=1", "y:t:yes", "n:t:no", "e:"], [], ["yes"]),
    (["t:First", "w:bad"], [], ["First", "[PILOT ERROR] Line 2: unknown instruction"]),
    (["t:First", "t missing colon"], [], ["First", "[PILOT ERROR] Line 2: expected instruction followed by :"]),
    (["j:z"], [], ["[PILOT ERROR] Line 1: jump label not found"]),
    (["a:#a", "e:"], ["oops"], ["[PILOT ERROR] Line 1: expected numeric answer 0-99"]),

]

for lines, answers, expected in CASES:
    source="\n".join(lines+["/RUN"]+answers+["/QUIT",""])
    out=subprocess.check_output([str(Path(".host-build/pilot_conformance").resolve())],input=source.encode(),timeout=5).decode()
    actual=out.rsplit("PILOT> ",2)[-2].replace("? ","")
    assert [s for s in actual.splitlines() if s and s!="[END]"]==expected,(lines,out)
# Console commands are case-insensitive, but /LIST must preserve source verbatim.
source = "\n".join(["t:vega test", "/list", "/run", "/NeW", "t:Mixed Case",
                    "e:", "/RuN", "/quIT", ""])
out=subprocess.check_output([str(Path(".host-build/pilot_conformance").resolve())],input=source.encode(),timeout=5).decode()
assert "t:vega test\r\n" in out and "vega test\r\n[END]" in out
assert "Mixed Case\r\n[END]" in out and "PILOT closed." in out
print(f"PASS PILOT {len(CASES)} portable cases plus mixed-case console commands")
