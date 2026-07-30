tell application "Terminal"
    activate
    do script "cd /Users/remington/Developer/marioparty-pad && env BUILD_DIR=/Users/remington/Developer/marioparty-pad/build-ios-metal DEVELOPMENT_TEAM=JRKTK7PN93 DEVICE_ID=00008103-000A10120EBB001E BUNDLE_ID=com.remington.mariopartypad ./scripts/Build-and-Install-iPad.sh > /tmp/mpp-signed-metal.log 2>&1 && echo SUCCESS > /tmp/mpp-signed-metal.done || echo FAILED > /tmp/mpp-signed-metal.done"
end tell
