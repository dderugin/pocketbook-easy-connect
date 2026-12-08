"use strict";

const manager = document.querySelector("#manager");
const status = document.querySelector("#status");
const dialog = document.querySelector("#edit");
const form = dialog.querySelector("form");
const title = dialog.querySelector("h2");
const message = dialog.querySelector("p");
const field = dialog.querySelector("label");
const name = field.querySelector("input");
const confirm = form.querySelector("button[type=submit]");
const archive = dialog.querySelector("a");
const current = manager.dataset.path;
let operation;
let selected;
let busy = false;

function itemPath(relative) {
    return current + (current ? "/" : "") + relative.split("/").map(encodeURIComponent).join("/");
}

async function change(action, path, body) {
    const response = await fetch("/" + action + "/" + path, {
        method: "POST",
        headers: {
            "Content-Type": "application/octet-stream",
            "X-Easy-Connect": manager.dataset.token
        },
        body
    });
    if (response.status !== 204) throw new Error(await response.text() || "The change failed.");
}

function reloadWithMessage(text) {
    try { sessionStorage.setItem("easy-connect-status", text); } catch {}
    location.reload();
}

try {
    const previous = sessionStorage.getItem("easy-connect-status");
    if (previous) {
        status.textContent = previous;
        sessionStorage.removeItem("easy-connect-status");
    }
} catch {}

const search = document.querySelector("#folder-search");
if (search) {
    const rows = Array.from(document.querySelectorAll(".list li"));
    const count = document.querySelector("#item-count");
    const empty = document.querySelector("#no-matches");
    const simplify = value => value.normalize("NFD").replace(/\p{M}/gu, "").toLocaleLowerCase();
    const names = rows.map(row => simplify(row.querySelector(".name").textContent));
    function filterFolder() {
        const query = simplify(search.value.trim());
        let shown = 0;
        rows.forEach((row, index) => {
            row.hidden = !names[index].includes(query);
            if (!row.hidden) shown++;
        });
        count.textContent = query ? shown + " of " + rows.length + " items" :
            rows.length + (rows.length === 1 ? " item" : " items");
        empty.hidden = shown !== 0;
    }
    search.closest(".search-box").hidden = false;
    search.addEventListener("input", filterFolder);
    empty.querySelector("button").addEventListener("click", () => {
        search.value = "";
        filterFolder();
        search.focus();
    });
}

function openDialog(action) {
    operation = action;
    const editing = action !== "actions" && action !== "remove";
    title.textContent = {
        actions: selected?.name,
        mkdir: "New folder",
        rename: "Rename",
        remove: selected?.folder ? "Remove folder?" : "Remove file?"
    }[action];
    name.disabled = !editing;
    field.hidden = !editing;
    name.value = action === "rename" ? selected.name : "";
    confirm.hidden = action === "actions";
    dialog.querySelector(".cancel").textContent = action === "actions" ? "Done" : "Cancel";
    confirm.textContent = action === "remove" ? "Remove permanently" : "Save";
    confirm.classList.toggle("danger", action === "remove");
    message.textContent = action === "remove"
        ? "“" + selected.name + "”" + (selected.folder ? " and everything inside it" : "") + " will be permanently removed."
        : "";
    dialog.querySelector(".actions").hidden = action !== "actions";
    archive.hidden = !selected?.folder;
    if (selected?.folder) archive.href = "/archive/" + selected.path;
    if (!dialog.open) dialog.showModal();
    if (editing) {
        name.focus();
        name.select();
    } else {
        dialog.querySelector(".cancel").focus();
    }
}

for (const button of document.querySelectorAll(".item-actions")) {
    button.addEventListener("click", () => {
        if (busy) return;
        const row = button.closest("li");
        selected = {
            name: row.querySelector(".name").textContent,
            path: row.dataset.path,
            folder: row.dataset.folder === "1"
        };
        openDialog("actions");
    });
}

manager.querySelector("#new-folder").addEventListener("click", () => {
    if (!busy) openDialog("mkdir");
});
dialog.querySelector(".rename").addEventListener("click", () => openDialog("rename"));
dialog.querySelector(".remove").addEventListener("click", () => openDialog("remove"));
dialog.querySelector(".cancel").addEventListener("click", () => dialog.close());
archive.addEventListener("click", () => dialog.close());

form.addEventListener("submit", async event => {
    event.preventDefault();
    if (busy || (operation !== "remove" && !name.value.trim())) return;
    busy = true;
    confirm.disabled = true;
    try {
        const path = operation === "mkdir" ? itemPath(name.value) : selected.path;
        if (operation === "mkdir" && name.value.includes("/")) throw new Error("Enter a single folder name.");
        await change(operation, path, operation === "rename" ? name.value : undefined);
        reloadWithMessage({mkdir: "Folder created.", rename: "Renamed.", remove: "Removed."}[operation]);
    } catch (error) {
        message.textContent = error.message;
    } finally {
        confirm.disabled = false;
        busy = false;
    }
});

const filePicker = manager.querySelector("#files");
const folderPicker = manager.querySelector("#folder");
const progress = document.querySelector("#upload-progress");
if (!("webkitdirectory" in folderPicker)) folderPicker.closest("label").hidden = true;

for (const picker of [filePicker, folderPicker]) {
    picker.addEventListener("change", async () => {
        if (!picker.files.length || busy) return;
        const files = Array.from(picker.files);
        const directories = new Set();
        let uploaded = 0;
        busy = true;
        filePicker.disabled = folderPicker.disabled = true;
        progress.max = files.length;
        progress.removeAttribute("value");
        progress.hidden = false;
        try {
            for (const file of files) {
                status.textContent = "Uploading " + (uploaded + 1) + " of " + files.length + "…";
                const relative = file.webkitRelativePath || file.name;
                const parts = relative.split("/");
                for (let i = 1; i < parts.length; i++) {
                    const path = itemPath(parts.slice(0, i).join("/"));
                    if (!directories.has(path)) {
                        await change("mkdir", path);
                        directories.add(path);
                    }
                }
                await change("upload", itemPath(relative), file);
                uploaded++;
                progress.value = uploaded;
            }
            reloadWithMessage(uploaded + (uploaded === 1 ? " file uploaded." : " files uploaded."));
        } catch (error) {
            reloadWithMessage(uploaded + " uploaded. " + error.message);
        } finally {
            busy = false;
            filePicker.disabled = folderPicker.disabled = false;
            progress.hidden = true;
        }
    });
}
