tell application "Terminal"
    activate
    do script "cd /Users/remington/Developer/marioparty-pad && rm -f /tmp/mp2-diagnostics-terminal.done && env PARTYPAD_GAME=marioparty2 BUILD_DIR=/Users/remington/Developer/marioparty-pad/build-ios-metal DEVELOPMENT_TEAM=JRKTK7PN93 DEVICE_ID=00008103-000A10120EBB001E BUNDLE_ID=com.remington.marioparty2pad ./scripts/Build-and-Install-iPad.sh > /tmp/mp2-diagnostics-terminal.log 2>&1 && echo SUCCESS > /tmp/mp2-diagnostics-terminal.done || echo FAILED > /tmp/mp2-diagnostics-terminal.done"
end tell
