# Included AFTER the original donor makefile, using its exact compiler flags.
# Explicit target only; no donor build, generated headers, dependency scan, or clean.
cps2_units := burn/drv/capcom/cps_draw burn/drv/capcom/cps_run burner/sdl/run
cps2_objects := $(addprefix $(CPS2_OUT)/obj/,$(addsuffix .o,$(cps2_units)))
cps2_comma := ,
cps2_linkflags = $(filter-out -Wl$(cps2_comma)-Map$(cps2_comma)%,$(LDFLAGS))

$(CPS2_OUT)/obj/%.o: $(CPS2_OUT)/src/%.cpp $(CPS2_OUT)/donor.signature
	@echo Compiling isolated hook $*...
	@$(CC) $(CXXFLAGS) -iquote src/$(dir $*) -MMD -MP -MF $(@:.o=.d) -MT $@ -c $< -o $@

$(CPS2_OUT)/obj/burn/drv/capcom/cps_draw.o: $(CPS2_ROOT)/cps2_capture.h
$(CPS2_OUT)/obj/burn/drv/capcom/cps_run.o: $(CPS2_ROOT)/cps2_practice.h $(CPS2_ROOT)/proven_startup.h
-include $(cps2_objects:.o=.d)

.PHONY: cps2_proven
cps2_proven: $(cps2_objects)
	@echo Linking isolated extractor with original MVC/XMVSF cache...
	@$(LD) -Wl,--image-base -Wl,0x10000000 -mconsole $(CFLAGS) $(cps2_linkflags) -Wl,-Map,$(CPS2_OUT)/extractor.map -o $(CPS2_ROOT)/runtime/mshvssf-proven.next.exe @$(CPS2_OUT)/link.rsp $(lib)
	@mv -f $(CPS2_ROOT)/runtime/mshvssf-proven.next.exe $(CPS2_ROOT)/runtime/mshvssf-proven.exe
