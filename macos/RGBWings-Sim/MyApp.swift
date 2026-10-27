import SwiftUI

@main struct MyApp: App {
    var body: some Scene {
        Window("RGBWings-Sim", id: "simulator") {
            ContentView()
        }
        .defaultSize(width: 1100, height: 740)
        .windowResizability(.contentMinSize)
    }
}
