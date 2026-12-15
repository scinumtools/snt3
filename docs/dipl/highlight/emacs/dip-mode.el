;;; dip-mode.el --- Syntax highlighter for DIPL. -*- coding: utf-8; lexical-binding: t; -*-

;; Copyright © 2026, by Ondrej Pego Jaura

;; Author: Ondrej Pego Jaura 
;; Version: 1.0.0
;; Created: 14. Sept. 2026
;; Keywords: languages, DIP
;; Homepage: https://github.com/scinumtools/snt3

;; This file is not part of GNU Emacs.

;;; License:

;; You can redistribute this program and/or modify it under the terms of the GNU General Public License version 2.

;;; Commentary:

;; Syntax highlighter for DIP serialization language

(defun dip-match-outside-comment-or-string (regexp limit)
  "Match REGEXP before LIMIT, ignoring matches in comments and strings."
  (catch 'match
    (while (re-search-forward regexp limit t)
      (let ((start (match-beginning 0)))
        (save-excursion
          (let ((state (syntax-ppss start)))
            (unless (or (nth 3 state) (nth 4 state))
              (throw 'match t))))))
    nil))

(defun dip-formatted-string-p (string-start)
  "Return non-nil when STRING-START is an f-prefixed DIPL string."
  (save-excursion
    (goto-char string-start)
    (while (and (> (point) (point-min))
                (memq (char-before) (list ?\" ?')))
      (backward-char))
    (and (> (point) (point-min))
         (memq (char-before) '(?f ?F)))))

(defun dip-match-template-reference (regexp limit)
  "Match REGEXP before LIMIT only inside f-prefixed DIPL strings."
  (catch 'match
    (while (re-search-forward regexp limit t)
      (let ((start (match-beginning 0)))
        (save-excursion
          (let ((state (syntax-ppss start)))
            (when (and (nth 3 state)
                       (dip-formatted-string-p (nth 8 state)))
              (throw 'match t))))))
    nil))

(setq dip-font-lock-keywords
      (let* (
            ;; define several category of keywords
            (x-keywords '("true" "false" "none"))
            (x-types '("float" "int" "bool" "str" "table" "map" "list" "link" "float32" "float64" "float128" "int16" "int32" "int64" "uint16" "uint32" "uint64"))
            (x-constants '("$source" "$unit" "$schema" "$override"))
            (x-events '("!options" "!labels" "!setup" "!constant" "!format" "!condition" "!tags" "!delimiter"))
            (x-metadata '("?descr" "?authors" "?title" "?journal" "?year" "?volume" "?issue" "?pages" "?doi" "?url" "?version" "?created" "?modified" "?license" "?rationale" "?native" "?requires" "?conflicts" "?implies" "?see" "?example" "?recommended_range" "?performance_impact" "?scientific_impact" "?deprecated" "?replacement" "?since" "?category" "?visibility"))
            (x-functions '("@if" "@elif" "@else" "@end"))

            ;; generate regex string for each category of keywords
            (x-keywords-regexp (regexp-opt x-keywords 'words))
            (x-types-regexp (regexp-opt x-types 'words))
            (x-constants-regexp (regexp-opt x-constants 'signs))
            (x-events-regexp (regexp-opt x-events 'signs))
            (x-metadata-regexp (regexp-opt x-metadata 'signs))
            (x-functions-regexp (regexp-opt x-functions 'signs)))

        `(
          (dip-match-collection-selector
           (0 'default t)
           (1 'dip-collection-bracket-face t)
           (3 'dip-collection-bracket-face t))
          (,x-types-regexp . 'font-lock-type-face)
          (,x-constants-regexp . 'font-lock-constant-face)
          (,x-events-regexp . 'dip-directive-face)
          (,x-metadata-regexp . 'dip-metadata-face)
          (,x-functions-regexp . 'font-lock-function-name-face)
          (,x-keywords-regexp . 'font-lock-keyword-face)
          ((lambda (limit)
             (dip-match-outside-comment-or-string "{{[^}\n]*}\\(?:\\[[^]\n]*\\]\\)?}" limit))
           (0 'dip-reference-face prepend))
          ((lambda (limit)
             (dip-match-outside-comment-or-string "{[^{}\n]*}\\[\\([0-9:., ]*\\)\\]" limit))
           (0 'dip-reference-face prepend)
           (1 'dip-slice-face prepend))
          ((lambda (limit)
             (dip-match-outside-comment-or-string "{[^{}\n]*}\\(?:\\[[^]\n]*\\)?" limit))
           (0 'dip-reference-face prepend))
          ((lambda (limit)
             (dip-match-template-reference "{{[^}\n]*}\\(?:\\[[^]\n]*\\]\\)?\\(?::[^}\n]*\\)?}" limit))
           (0 'dip-reference-face prepend))
          (dip-match-number . 'my-number-face)
          ;; note: order above matters, because once colored, that part won't change.
          ;; in general, put longer words first
          )))

(defface dip-metadata-face
  '((t :foreground "#4f8585"))
  "Subdued face for DIPL provenance metadata.")

(defface dip-directive-face
  '((t :foreground "#806a58"))
  "Subdued face for DIPL property directives.")

(defface dip-reference-face
  '((t :foreground "#a66f43"))
  "Subtle face for DIPL references and template substitutions.")

(defface dip-slice-face
  '((t :foreground "#c18a5d"))
  "Subtle face for DIPL reference slice indices.")

(defface dip-collection-bracket-face
  '((t :foreground "#888888"))
  "Gray face for brackets around DIPL collection item keys.")

(defface my-number-face
  '((t :foreground "#d47b7b"))
  "Face for highlighting numbers")

(defconst dip-number-regexp
  "-?\\b[0-9]+\\(?:\\.[0-9]*\\)?\\(?:[eE][-+]?[0-9]+\\)?\\b\\.?"
  "Regular expression matching a DIPL numeric literal.")

(defconst dip-collection-path-regexp
  "^[ \t]*[[:alnum:]_-]+\\(?:\\[[[:alnum:]_,-]*\\]\\)?\\(?:\\.[[:alnum:]_-]+\\(?:\\[[[:alnum:]_,-]*\\]\\)?\\)*"
  "Regular expression matching the node path at the start of a DIPL line.")

(defun dip-match-collection-selector (limit)
  "Match a collection item selector before LIMIT in a node path.
Selectors in array values, dimensions, references, and comments are excluded."
  (catch 'match
    (while (re-search-forward "\\(\\[\\)\\([[:alnum:]_,-]*\\)\\(\\]\\)" limit t)
      (let ((selector-start (match-beginning 0)))
        (when (save-excursion
                (beginning-of-line)
                (save-match-data
                  (and (looking-at dip-collection-path-regexp)
                       (< selector-start (match-end 0)))))
          (throw 'match t))))
    nil))

(defun dip-match-number (limit)
  "Match a DIPL number before LIMIT, excluding comments and strings."
  (catch 'match
    (while (re-search-forward dip-number-regexp limit t)
      (let ((start (match-beginning 0)))
        (save-excursion
          (let ((state (syntax-ppss start)))
            (unless (or (nth 3 state) (nth 4 state))
              (throw 'match t))))))
    nil))

(defvar dip-mode-syntax-table
  (let ((st (make-syntax-table)))
    (modify-syntax-entry ?# "<" st)
    (modify-syntax-entry ?\n ">" st)
    (modify-syntax-entry ?\" "\"" st)
    (modify-syntax-entry ?\' "\"" st)
    (modify-syntax-entry ?{ "." st)
    (modify-syntax-entry ?} "." st)
    st)
  "Syntax table for dip-mode")

;;;###autoload
(define-derived-mode dip-mode fundamental-mode "DIPL"
  "Major mode for editing DIPL source files."

  ;; code for syntax highlighting
  (setq font-lock-defaults '((dip-font-lock-keywords))))

;; add the mode to the `features' list
(provide 'dip-mode)

;;; dip-mode.el ends here
