// swift-tools-version:5.9
import PackageDescription

let package = Package(
    name: "visteon-studio",
    platforms: [.macOS(.v14)],
    targets: [
        .target(name: "StudioCore"),
        .executableTarget(name: "vstudio", dependencies: ["StudioCore"]),
        // The former design tools remain in the tree for old projects only.
        .executableTarget(name: "VisteonStudio", dependencies: ["StudioCore"], exclude: [
            "CustomizationView.swift", "EditorView.swift", "SimulatorView.swift",
            "FirmwareViews.swift", "StudioModel.swift", "MIB2Theme.swift",
            "ExecutiveEmulatorLauncher.swift",
        ]),
        .testTarget(name: "StudioCoreTests", dependencies: ["StudioCore"]),
        .testTarget(name: "VisteonStudioTests", dependencies: ["VisteonStudio", "StudioCore"]),
    ]
)
