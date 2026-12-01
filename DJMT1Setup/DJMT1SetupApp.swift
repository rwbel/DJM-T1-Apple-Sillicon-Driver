//===----------------------------------------------------------------------===//
// DJMT1SetupApp.swift
// DJM-T1 Setup Application (replaces DJM-T1 Setup.app v1.2.0)
// macOS 27+ | Apple Silicon (arm64e)
// Uses DJMT1AudioClientLib instead of PioneerDJMSetup.framework
//===----------------------------------------------------------------------===//

import Cocoa
import DJMT1AudioClientLib

@main
class DJMT1SetupApp: NSObject, NSApplicationDelegate {

    var window: NSWindow!
    let client = DJMT1AudioClient.sharedClient()

    func applicationDidFinishLaunching(_ notification: Notification) {
        print("DJM-T1 Setup v2.0.0 (DriverKit)")
        
        // Connect to driver
        let connectResult = client.connectToDriver()
        print("Connect result: \(connectResult.rawValue)")
        
        // Check USB connection
        let usbResult = client.isUSBConnection(.dJMT1ProductDJMT1)
        print("USB Connection: \(usbResult.rawValue)")
        
        if usbResult == .dJMT1ReturnSuccess {
            // Get current input audio index for channel 1-2
            var index: NSUInteger = 0
            let getResult = client.getCurrentUSBInputAudioIndex(
                .dJMT1ProductDJMT1,
                channel: .dJMT1InputChannel1_2,
                index: &index
            )
            print("Current input index: \(index) (result: \(getResult.rawValue))")
            
            // Register input audio change callback
            client.registerInputAudioChangedCallback(.dJMT1ProductDJMT1) { channel, inputIndex in
                print("Input audio changed: channel=\(channel) index=\(inputIndex)")
            }
        }
    }

    func applicationWillTerminate(_ notification: Notification) {
        client.disconnect()
    }
}

//===----------------------------------------------------------------------===//
// MainMenu.stub (programmatic UI)
//===----------------------------------------------------------------------===//

extension DJMT1SetupApp {
    func createWindow() {
        window = NSWindow(
            contentRect: NSMakeRect(0, 0, 600, 400),
            styleMask: [.titled, .closable, .miniaturizable, .resizable],
            backing: .buffered,
            defer: false
        )
        window.title = "DJM-T1 Setup"
        window.center()
        
        let contentView = NSView(frame: window.contentView!.frame)
        window.contentView = contentView
        
        // Status label
        let statusLabel = NSTextField(labelWithString: "DJM-T1 DriverKit Driver v2.0.0")
        statusLabel.frame = NSMakeRect(20, 350, 300, 20)
        contentView.addSubview(statusLabel)
        
        // Connect button
        let connectButton = NSButton(title: "Connect to Driver", target: self, action: #selector(connectClicked))
        connectButton.frame = NSMakeRect(20, 300, 140, 32)
        contentView.addSubview(connectButton)
        
        // Input selector dropdown
        let inputSelector = NSPopUpButton(frame: NSMakeRect(20, 250, 140, 32))
        inputSelector.addItem(withTitle: "CD/LINE")
        inputSelector.addItem(withTitle: "LINE")
        inputSelector.addItem(withTitle: "DIGITAL")
        inputSelector.addItem(withTitle: "PHONO")
        inputSelector.addItem(withTitle: "USB")
        inputSelector.target = self
        inputSelector.action = #selector(inputChanged)
        contentView.addSubview(inputSelector)
        
        window.makeKeyAndOrderFront(nil)
    }

    @objc func connectClicked() {
        let result = client.connectToDriver()
        print("Connect: \(result.rawValue)")
    }

    @objc func inputChanged(sender: NSPopUpButton) {
        let index = sender.indexOfSelectedItem
        let result = client.setUSBInputAudio(
            .dJMT1ProductDJMT1,
            channel: .dJMT1InputChannel1_2,
            index: NSUInteger(index)
        )
        print("Set input: \(result.rawValue) index=\(index)")
    }
}
