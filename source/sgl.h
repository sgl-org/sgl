/* source/sgl.h
 *
 * MIT License
 *
 * Copyright(c) 2023-present All contributors of SGL  
 * Document reference link: https://sgl-docs.readthedocs.io
 * 
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef  __SGL_H__
#define  __SGL_H__ 

#include <sgl_list.h>
#include <sgl_core.h>
#if CONFIG_SGL_PAGE_MANAGER
#include <sgl_page_manager.h>
#endif
#include <sgl_anim.h>
#include <sgl_types.h>
#include <sgl_font.h>
#include <sgl_fs.h>
#include "widgets/line/sgl_line.h"
#include "widgets/rect/sgl_rect.h"
#include "widgets/rect_ext/sgl_rect_ext.h"
#include "widgets/circle/sgl_circle.h"
#include "widgets/ring/sgl_ring.h"
#include "widgets/arc/sgl_arc.h"
#include "widgets/spinner/sgl_spinner.h"
#include "widgets/button/sgl_button.h"
#include "widgets/slider/sgl_slider.h"
#include "widgets/progress/sgl_progress.h"
#include "widgets/label/sgl_label.h"
#include "widgets/label_ext/sgl_label_ext.h"
#include "widgets/slimlabel/sgl_slimlabel.h"
#include "widgets/arc_label/sgl_arc_label.h"
#include "widgets/switch/sgl_switch.h"
#include "widgets/msgbox/sgl_msgbox.h"
#include "widgets/toast/sgl_toast.h"
#include "widgets/textline/sgl_textline.h"
#include "widgets/textbox/sgl_textbox.h"
#include "widgets/textedit/sgl_textedit.h"
#include "widgets/checkbox/sgl_checkbox.h"
#include "widgets/icon/sgl_icon.h"
#include "widgets/viewlist/sgl_viewlist.h"
#include "widgets/numberkbd/sgl_numberkbd.h"
#include "widgets/keyboard/sgl_keyboard.h"
#include "widgets/unzip_image/sgl_unzip_image.h"
#include "widgets/led/sgl_led.h"
#include "widgets/2dball/sgl_2dball.h"
#include "widgets/dropdown/sgl_dropdown.h"
#include "widgets/scope/sgl_scope.h"
#include "widgets/img/sgl_img.h"
#include "widgets/img_ext/sgl_img_ext.h"
#include "widgets/polygon/sgl_polygon.h"
#include "widgets/box/sgl_box.h"
#include "widgets/canvas/sgl_canvas.h"
#include "widgets/bar/sgl_bar.h"
#include "widgets/win/sgl_win.h"
#include "widgets/winslate/sgl_winslate.h"
#include "widgets/chart/sgl_chart.h"
#include "widgets/textlist/sgl_textlist.h"
#include "widgets/qrcode/sgl_qrcode.h"
#include "widgets/barcode/sgl_barcode.h"
#include "widgets/table/sgl_table.h"
#include "widgets/spectrum/sgl_spectrum.h"
#include "widgets/battery/sgl_battery.h"
#include "widgets/charge/sgl_charge.h"
#include "widgets/gauge/sgl_gauge.h"
#include "widgets/sprite/sgl_sprite.h"
#include "widgets/analogclock/sgl_analogclock.h"
#include "widgets/digitalclock/sgl_digitalclock.h"
#include "widgets/statusbar/sgl_statusbar.h"
#include "widgets/roller/sgl_roller.h"
#include "widgets/launcher/sgl_launcher.h"
#include "widgets/filebrowser/sgl_filebrowser.h"
#include "widgets/explorer/sgl_explorer.h"
#include "widgets/filedialog/sgl_filedialog.h"
#include "widgets/gif/sgl_gif.h"
#include "widgets/gifdec/sgl_gifdec.h"
#include "widgets/avi/sgl_avi.h"
#include "widgets/curve/sgl_curve.h"
#include "widgets/stepper/sgl_stepper.h"
#include "widgets/menu/sgl_menu.h"
#include "widgets/span/sgl_span.h"
#include "widgets/calendar/sgl_calendar.h"
#include "widgets/coverflow/sgl_coverflow.h"
#include "widgets/scrollview/sgl_scrollview.h"
#include "widgets/tabview/sgl_tabview.h"
#include "widgets/scale/sgl_scale.h"
#include "fs/fatfs/sgl_fatfs.h"
#include "fs/littlefs/sgl_littlefs.h"
#include "fs/ramfs/sgl_ramfs.h"
#include "fs/winfs/sgl_winfs.h"
#include "components/timer/sgl_timer.h"
#include "components/3dvortex/sgl_3dvortex.h"

#endif // __SGL_H__
