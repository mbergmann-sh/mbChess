// mbChess installer: the book of the chess school (PDF). Start menu shortcut to it.
// SPDX-License-Identifier: GPL-3.0-or-later

function Component()
{
}

Component.prototype.createOperations = function()
{
    component.createOperations();
    if (systemInfo.productType !== "windows")
        return;
    var de = installer.value("MbLanguage") === "de";
    var file = installer.value("MbSchoolBookFile");
    if (!file)
        return;
    component.addOperation("CreateShortcut", "@TargetDir@/" + file,
                           "@StartMenuDir@/" + (de ? "Lerne Schach mit mbChess" : "Learn chess with mbChess") + ".lnk",
                           "workingDirectory=@TargetDir@");
}
