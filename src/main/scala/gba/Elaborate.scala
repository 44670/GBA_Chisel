package gba

import _root_.circt.stage.ChiselStage
import java.nio.charset.StandardCharsets
import java.nio.file.Files
import java.nio.file.Path
import scala.sys.process.Process

object Elaborate extends App {
  val generatedDir = Path.of("generated")
  val intermediateDir = Path.of("target", "elaborate")
  Files.createDirectories(generatedDir)
  Files.createDirectories(intermediateDir)

  val firrtlPath = intermediateDir.resolve("GbaTop.fir")
  val verilogPath = generatedDir.resolve("GbaTop.v")

  val firrtl = ChiselStage.emitCHIRRTL(new GbaTop)
  Files.writeString(firrtlPath, firrtl, StandardCharsets.UTF_8)

  val firtoolCommand = Seq(
    "firtool",
    "--verilog",
    "-disable-all-randomization",
    "-strip-debug-info",
    "-default-layer-specialization=enable",
    firrtlPath.toString,
    "-o",
    verilogPath.toString
  )

  val exitCode = Process(firtoolCommand).!
  if (exitCode != 0) {
    sys.error(s"firtool failed with exit code $exitCode")
  }
}
