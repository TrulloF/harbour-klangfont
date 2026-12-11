import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property var fx: klangfont.effects

    // room size, damping, width, level
    readonly property var reverbPresets: [
        { name: qsTr("Zimmer"),     values: { reverbRoom: 0.2,  reverbDamp: 0.4, reverbWidth: 0.5, reverbLevel: 0.5 } },
        { name: qsTr("Standard"),   values: { reverbRoom: 0.2,  reverbDamp: 0.0, reverbWidth: 0.5, reverbLevel: 0.9 } },
        { name: qsTr("Saal"),       values: { reverbRoom: 0.6,  reverbDamp: 0.3, reverbWidth: 0.8, reverbLevel: 0.7 } },
        { name: qsTr("Kirche"),     values: { reverbRoom: 0.85, reverbDamp: 0.2, reverbWidth: 1.0, reverbLevel: 0.8 } },
        { name: qsTr("Kathedrale"), values: { reverbRoom: 0.97, reverbDamp: 0.1, reverbWidth: 1.0, reverbLevel: 0.9 } }
    ]

    function presetIndex() {
        for (var i = 0; i < reverbPresets.length; ++i) {
            var v = reverbPresets[i].values
            var match = true
            for (var k in v)
                if (Math.abs(fx[k] - v[k]) > 0.005)
                    match = false
            if (match)
                return i
        }
        return reverbPresets.length // custom
    }

    readonly property var interpolations: [0, 1, 4, 7]

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: qsTr("Standardwerte wiederherstellen")
                onClicked: klangfont.resetEffects()
            }
        }

        Column {
            id: column
            width: parent.width

            PageHeader {
                title: qsTr("Klang")
                description: qsTr("Hall, Chorus, Anzeige und Qualität")
            }

            // ---------------------------------------------------- reverb
            SectionHeader { text: qsTr("Hall") }

            TextSwitch {
                text: qsTr("Hall")
                description: qsTr("Wie stark jeder Kanal hallt, legt die MIDI-Datei fest; hier wird der Raum eingestellt.")
                checked: page.fx.reverbOn
                automaticCheck: false
                onClicked: klangfont.setEffect("reverbOn", !checked)
            }

            Column {
                width: parent.width
                enabled: page.fx.reverbOn
                opacity: enabled ? 1 : Theme.opacityLow

                ComboBox {
                    label: qsTr("Raum")
                    currentIndex: page.presetIndex()
                    menu: ContextMenu {
                        Repeater {
                            model: page.reverbPresets
                            MenuItem {
                                text: modelData.name
                                onClicked: klangfont.setEffects(modelData.values)
                            }
                        }
                        MenuItem {
                            text: qsTr("Eigene Einstellung")
                            enabled: false
                        }
                    }
                }
                EffectSlider {
                    key: "reverbRoom"
                    label: qsTr("Raumgröße")
                    minimumValue: 0; maximumValue: 1; stepSize: 0.01
                }
                EffectSlider {
                    key: "reverbDamp"
                    label: qsTr("Dämpfung (dunkler Klang)")
                    minimumValue: 0; maximumValue: 1; stepSize: 0.01
                }
                EffectSlider {
                    key: "reverbWidth"
                    label: qsTr("Stereobreite")
                    minimumValue: 0; maximumValue: 1; stepSize: 0.01
                }
                EffectSlider {
                    key: "reverbLevel"
                    label: qsTr("Pegel")
                    minimumValue: 0; maximumValue: 1; stepSize: 0.01
                }
            }

            // ---------------------------------------------------- chorus
            SectionHeader { text: qsTr("Chorus") }

            TextSwitch {
                text: qsTr("Chorus")
                description: qsTr("Macht Streicher, Flächen und Gitarren breiter.")
                checked: page.fx.chorusOn
                automaticCheck: false
                onClicked: klangfont.setEffect("chorusOn", !checked)
            }

            Column {
                width: parent.width
                enabled: page.fx.chorusOn
                opacity: enabled ? 1 : Theme.opacityLow

                TextSwitch {
                    text: qsTr("Chorus auf Schlaginstrumenten")
                    description: qsTr("Aus: Schlagzeug, Pauken und andere Schlaginstrumente bleiben trocken und klar, die übrigen Instrumente behalten den Chorus.")
                    checked: page.fx.chorusDrums
                    automaticCheck: false
                    onClicked: klangfont.setEffect("chorusDrums", !checked)
                }
                EffectSlider {
                    key: "chorusVoices"
                    label: qsTr("Stimmen")
                    minimumValue: 1; maximumValue: 20; stepSize: 1
                    decimals: 0
                }
                EffectSlider {
                    key: "chorusLevel"
                    label: qsTr("Pegel")
                    minimumValue: 0; maximumValue: 10; stepSize: 0.1
                    decimals: 1
                }
                EffectSlider {
                    key: "chorusSpeed"
                    label: qsTr("Geschwindigkeit")
                    minimumValue: 0.1; maximumValue: 5; stepSize: 0.05
                    unit: "Hz"
                }
                EffectSlider {
                    key: "chorusDepth"
                    label: qsTr("Tiefe")
                    minimumValue: 0; maximumValue: 40; stepSize: 0.5
                    decimals: 1
                    unit: "ms"
                }
            }

            // --------------------------------------------------- display
            SectionHeader { text: qsTr("Anzeige") }

            ComboBox {
                label: qsTr("Farben")
                description: qsTr("Tippe auf die Anzeige im Player, um zwischen Kanälen, Spektrum und Oszilloskop zu wechseln.")
                currentIndex: klangfont.colorScheme
                menu: ContextMenu {
                    MenuItem { text: qsTr("Klassisch (grün, gelb, rot)"); onClicked: klangfont.colorScheme = 0 }
                    MenuItem { text: qsTr("Regenbogen"); onClicked: klangfont.colorScheme = 1 }
                    MenuItem { text: qsTr("Ambiente"); onClicked: klangfont.colorScheme = 2 }
                }
            }

            // --------------------------------------------------- quality
            SectionHeader { text: qsTr("Qualität") }

            ComboBox {
                label: qsTr("Interpolation")
                description: qsTr("Höhere Stufen klingen sauberer, brauchen aber mehr Rechenleistung.")
                currentIndex: Math.max(0, page.interpolations.indexOf(page.fx.interpolation))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Keine"); onClicked: klangfont.setEffect("interpolation", 0) }
                    MenuItem { text: qsTr("Linear"); onClicked: klangfont.setEffect("interpolation", 1) }
                    MenuItem { text: qsTr("4. Ordnung (Standard)"); onClicked: klangfont.setEffect("interpolation", 4) }
                    MenuItem { text: qsTr("7. Ordnung (beste)"); onClicked: klangfont.setEffect("interpolation", 7) }
                }
            }

            EffectSlider {
                key: "polyphony"
                label: qsTr("Polyphonie (gleichzeitige Stimmen)")
                minimumValue: 64; maximumValue: 1024; stepSize: 64
                decimals: 0
            }
        }

        VerticalScrollDecorator { }
    }
}
