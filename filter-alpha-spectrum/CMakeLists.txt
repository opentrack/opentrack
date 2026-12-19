if(MSVC)
    # ui_ftnoir_alpha_spectrum_filtercontrols.h(715,98):
    # warning C4125: decimal digit terminates octal escape sequence
    #    info_pos_brownian_value->setText(QCoreApplication::translate("UICdialog_alpha_spectrum", "0.000 / 0.000 / \316\2240.000 / 0%", nullptr));
    add_compile_options(-wd4125)
endif ()
otr_module(filter-alpha-spectrum)
