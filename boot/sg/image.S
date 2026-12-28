.section .rodata.sg_image, "a"
.balign 16
.global sg_image
.global sg_image_end
sg_image:
.incbin "build/sg/sg.bin"
sg_image_end:
