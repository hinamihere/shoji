shoji 1

window "Settings" {
    size 400 300
    column {
        padding 12 gap 8 grow 1
        label "Name"
        textfield ID_NAME placeholder "Your name"
        label "Volume"
        slider ID_VOLUME min 0 max 100 step 5
        checkbox ID_NOTIFY "Show notifications" checked
        spacer
        row {
            gap 8 align end
            button ID_CANCEL "Cancel" cancel
            button ID_SAVE "Save" default
        }
    }
}
