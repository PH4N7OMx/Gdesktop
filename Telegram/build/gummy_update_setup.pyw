"""Interactive Windows setup for GummyGram signing keys."""

import tkinter as tk
from tkinter import messagebox, ttk

from gummy_update_keys import InvalidSignature, LOCAL_KEYS, PUBLIC, create_keys


def setup(window):
    window.title("GummyGram - Signing keys")
    window.resizable(False, False)
    panel = ttk.Frame(window, padding=20)
    panel.pack()
    ttk.Label(panel, text="Create signing keys", font=("Segoe UI", 14, "bold")).grid(
        row=0, columnspan=2, sticky="w")
    ttk.Label(panel, text="Use one passphrase of at least 16 characters. Save it in your password manager.").grid(
        row=1, columnspan=2, sticky="w", pady=(4, 12))
    status = tk.StringVar()

    def paste(entry):
        try:
            text = window.clipboard_get()
        except tk.TclError:
            status.set("No text available. Copy the passphrase and try again.")
            return "break"
        if not text or any(c in text for c in "\r\n\0"):
            status.set("Copy only the passphrase, without line breaks.")
            return "break"
        entry.delete(0, tk.END)
        entry.insert(0, text)
        entry.focus_set()
        return "break"

    fields = []
    for row, label in ((2, "Passphrase"), (4, "Confirm passphrase")):
        ttk.Label(panel, text=label).grid(row=row, column=0, sticky="w")
        value = tk.StringVar()
        fields.append(value)
        entry = ttk.Entry(panel, textvariable=value, show="*", exportselection=False)
        entry.grid(row=row + 1, column=0, sticky="ew", pady=(3, 10))
        entry.bind("<<Paste>>", lambda event: paste(event.widget))
        ttk.Button(panel, text="Paste", command=lambda e=entry: paste(e)).grid(
            row=row + 1, column=1, padx=(10, 0), pady=(3, 10))
        if row == 2:
            entry.focus_set()

    def validate(*_):
        first, second = (field.get() for field in fields)
        if len(first) < 16:
            reason = f"{len(first)} of 16 characters minimum"
        elif first != second:
            reason = "Confirm the passphrase." if not second else "Passphrases do not match."
        else:
            reason = ""
        status.set(reason or "Passphrases match.")
        create.configure(state="disabled" if reason else "normal")

    def submit():
        try:
            create_keys(LOCAL_KEYS, fields[0].get().encode("utf-8"), install_public=PUBLIC)
        except (ValueError, TypeError, InvalidSignature, KeyError, OSError) as error:
            messagebox.showerror("Setup failed", str(error) or "Invalid signature", parent=window)
            return
        for field in fields:
            field.set("")
        messagebox.showinfo("GummyGram", f"Encrypted keys saved in:\n{LOCAL_KEYS}\n\n"
                            "Public trust installed and verified. Nothing was uploaded.", parent=window)
        window.destroy()

    ttk.Label(panel, textvariable=status).grid(row=6, columnspan=2, sticky="w")
    ttk.Label(panel, text=f"Encrypted keys: {LOCAL_KEYS}\nOnly public files go into the project. Nothing is uploaded.").grid(
        row=7, columnspan=2, sticky="w", pady=12)
    create = ttk.Button(panel, text="Create keys", command=submit)
    create.grid(row=8, column=0, sticky="e")
    ttk.Button(panel, text="Cancel", command=window.destroy).grid(row=8, column=1, padx=(10, 0))
    for field in fields:
        field.trace_add("write", validate)
    validate()


if __name__ == "__main__":
    root = tk.Tk()
    setup(root)
    root.mainloop()
