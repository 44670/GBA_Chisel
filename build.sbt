ThisBuild / scalaVersion := "2.13.18"
ThisBuild / version := "0.1.0-SNAPSHOT"
ThisBuild / organization := "gba.chisel"

val chiselVersion = "7.12.0"

lazy val root = (project in file("."))
  .settings(
    name := "gba-chisel",
    libraryDependencies += "org.chipsalliance" %% "chisel" % chiselVersion,
    addCompilerPlugin("org.chipsalliance" %% "chisel-plugin" % chiselVersion cross CrossVersion.full),
    scalacOptions ++= Seq(
      "-unchecked",
      "-deprecation",
      "-feature",
      "-language:reflectiveCalls",
      "-Xcheckinit",
      "-Ymacro-annotations"
    )
  )
