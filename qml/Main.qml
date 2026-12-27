pragma ComponentBehavior: Bound
import QtQuick
import Freesbee.UI
import Freesbee.Notes

FreesbeeWindow {
    id: window

    required property NotesController controller

    width: 900
    height: 614
    minimumWidth: 640
    minimumHeight: 420
    visible: true
    title: qsTr("Notes")
    appName: qsTr("Notes")
    helpPage: "notes"
    menus: view.menus

    Component.onCompleted: {
        if (window.controller.startDark)
            Theme.dark = true
    }

    onClosing: window.controller.flushSave()

    NotesView {
        id: view
        anchors.fill: parent
        controller: window.controller
        onCloseWindowRequested: window.close()
    }
}
