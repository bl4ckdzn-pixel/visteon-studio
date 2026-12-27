// swift-tools-version:5.9
import PackageDescription

let package = Package(
    name: "visteon-studio",
    platforms: [.macOS(.v14)],
    targets: [
        .target(name: "StudioCore"),
        .executableTarget(name: "vstudio", dependencies: ["StudioCore"]),
        .executableTarget(name: "VisteonStudio", dependencies: ["StudioCore"]),
        .testTarget(name: "StudioCoreTests", dependencies: ["StudioCore"]),
        .testTarget(name: "VisteonStudioTests", dependencies: ["VisteonStudio"]),
    ]
)
