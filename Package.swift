// swift-tools-version:5.9
// Root-level manifest so SwiftPM can see /core-c directly: the C engine is compiled
// from source for every Apple platform slice, no prebuilt binary needed.
import PackageDescription

let package = Package(
    name: "PanchangKit",
    platforms: [.iOS(.v17), .watchOS(.v10), .macOS(.v14)],
    products: [
        .library(name: "PanchangKit", targets: ["PanchangKit"]),
    ],
    targets: [
        .target(
            name: "CPanchang",
            path: "core-c",
            exclude: ["CMakeLists.txt"],
            sources: ["src"],
            publicHeadersPath: "include",
            cSettings: [.headerSearchPath("src")]
        ),
        .target(
            name: "PanchangKit",
            dependencies: ["CPanchang"],
            path: "ios-watchos/Sources/PanchangKit"
        ),
        .testTarget(
            name: "PanchangKitTests",
            dependencies: ["PanchangKit"],
            path: "ios-watchos/Tests/PanchangKitTests"
        ),
    ],
    cLanguageStandard: .c99
)
