shoji 1

// Every phase-2 widget, and .sj styles.
style button { radius 3 }
style card { bg #e9eef6 border #c5d0e0 1 radius 6 }
style warn : danger { radius 12 hover { bg #e05545 } }

window "Gallery" {
    size 560 420  padding 12 gap 8
    tabs PAGES grow 1 {
        tab "Choices" {
            padding 10 gap 10
            row {
                gap 12 grow 1
                column CARD {
                    style card padding 10 gap 6
                    label "Size"
                    radios SIZE {
                        gap 4
                        radio R_SMALL "Small"
                        radio "Medium" value 5 checked
                        radio R_LARGE "Large" value 9
                    }
                }
                separator
                column {
                    gap 6 grow 1
                    dropdown COLOR placeholder "Pick a color" { item "Red" item "Green" item "Blue" }
                    list FILES rows 5 grow 1 placeholder "No files"
                }
            }
            radios ALIGN horizontal { gap 12 radio "Left" radio "Center" radio "Right" }
        }
        tab "Scroll" {
            padding 10
            scroll SCROLL grow 1 {
                column LINES {
                    padding 6 gap 4
                    label FIRST "Line 1"
                    label "Line 2"  label "Line 3"  label "Line 4"  label "Line 5"
                    label "Line 6"  label "Line 7"  label "Line 8"  label "Line 9"
                    label "Line 10" label "Line 11" label "Line 12" label "Line 13"
                    label "Line 14" label "Line 15" label "Line 16" label "Line 17"
                    label "Line 18" label "Line 19" label "Line 20"
                    button DEEP "At the bottom"
                }
            }
        }
        tab "Image" {
            padding 10
            image PICTURE grow 1
        }
    }
    row {
        gap 8 align end
        button QUIT "Close" style warn cancel
    }
}

dialog CONFIRM "Close the gallery?" {
    label "Nothing here is saved."
    row {
        gap 8 align end
        button STAY "Stay" cancel
        button LEAVE "Close" style warn default
    }
}
