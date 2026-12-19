import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

// Shell loads and unloads stylesheet.css. Never access authentication objects.
export default class LockStyle extends Extension {
    enable() {}
    disable() {}
}
