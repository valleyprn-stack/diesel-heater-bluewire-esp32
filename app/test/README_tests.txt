Alert-logic tests (run on a PC, no phone needed). From the source folder:
  javac -encoding UTF-8 -cp json.jar -d out src/com/jr/shedheater/{Status,Settings,Detector,StatusJson}.java test/com/jr/shedheater/*.java
  java -cp out com.jr.shedheater.DetectorTest            (47 checks: made-up heater runs, every 10 s - one heater, unchanged in v2.0)
  java -cp out:json.jar com.jr.shedheater.ParseTest test/live_off.json   (the real /api/status from Nov 4)
json.jar = org.json from Maven (org.json:json:20240303). Android has it built in.
v2.0, two heaters:
  java -cp out:json.jar com.jr.shedheater.DualTest test/live_v2_off.json   (a status made by firmware v2.0 itself,
       edited through a two-heater evening: per-heater slots + names, helper, fault, banner warning, shut-off,
       heater 2 unplugged, old JSON)
