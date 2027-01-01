#include "../src/platform/windows/image_scaling.hpp"
#include "../src/platform/windows/image_test_access.hpp"
#include "../src/platform/windows/image_projection_budget.hpp"
#include "image_scaling_oracle.hpp"
#include "png_image_fixtures.hpp"
#include "image_variant_budget_fixtures.hpp"
#include <dcl/windows_bars.hpp>
#include <dcl/windows_color_lists.hpp>
#include <dcl/windows_tabs.hpp>
#include <dcl/forms.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_image_edit.hpp>
#include "../src/platform/windows/bar_test_access.hpp"
#include "image_file_import_tests.inc"

namespace DclTests::Geometry
{
	namespace
	{
		void ImageProjectionReservations()
		{
			constexpr std::uint64_t ImageProjectionBytes = 64ull * 1024 * 1024;
			using Detail::TImageProjectionBudget;
			using Detail::TImageProjectionReservation;
			auto Budget = std::make_shared<TImageProjectionBudget>();
			{
				TImageProjectionReservation Old(Budget, ImageProjectionBytes / 2);
				{
					TImageProjectionReservation Candidate(Budget, ImageProjectionBytes / 4);
					{
						TImageProjectionReservation Work(Budget, ImageProjectionBytes / 4);
						CHECK(Budget->GetUsed() == ImageProjectionBytes);
						Candidate.SetMeasuredBytes(ImageProjectionBytes / 4 + 1);
						CHECK(Budget->GetUsed() == ImageProjectionBytes + 1);
						CHECK(Budget->GetMeasuredPeak() == ImageProjectionBytes + 1);
						CHECK(Throws<std::overflow_error>(
							[&]
							{
								TImageProjectionReservation Extra(Budget, UINT64_MAX);
							}));
					}
					Candidate.SetMeasuredBytes(ImageProjectionBytes / 4 + 1);
					CHECK(Budget->GetUsed() == ImageProjectionBytes * 3 / 4 + 1);
					TImageProjectionReservation Moved(std::move(Candidate));
					CHECK(Moved.GetBytes() == ImageProjectionBytes / 4 + 1);
					bool Refused = false;
					std::thread Other(
						[&]
						{
							Refused = Throws<std::logic_error>(
										  [&]
										  {
											  TImageProjectionReservation Foreign(Budget, 1);
										  }) &&
								Throws<std::logic_error>(
									[&]
									{
										Moved.GetBytes();
									});
						});
					Other.join();
					CHECK(Refused && Budget->GetUsed() == ImageProjectionBytes * 3 / 4 + 1);
					const auto Independent = std::make_shared<TImageProjectionBudget>();
					TImageProjectionReservation OtherList(Independent, ImageProjectionBytes);
					CHECK(Independent->GetUsed() == ImageProjectionBytes && Budget->GetUsed() == ImageProjectionBytes * 3 / 4 + 1);
				}
				CHECK(Budget->GetUsed() == ImageProjectionBytes / 2);
			}
			CHECK(Budget->GetUsed() == 0 && Budget->GetPeak() == ImageProjectionBytes + 1);
			const std::weak_ptr<TImageProjectionBudget> Lifetime = Budget;
			{
				TImageProjectionReservation Retained(Budget, 1024);
				Budget.reset();
				CHECK(!Lifetime.expired());
				CHECK(Retained.GetBytes() == 1024);
				Retained.SetMeasuredBytes(1536);
				CHECK(Retained.GetBytes() == 1536);
			}
			CHECK(Lifetime.expired());
			std::printf(
				"IMAGE_PROJECTION_BUDGET exact_64MiB=1 old_generations=charged temporary_overlap=charged measured_overshoot=refused prior_charge_preserved=1 independent_lists=1 move_owner=1 source_lifetime_independent=1 thread_refusal=1\n");
		}

		TImageEntry VariantSource(int Width, int Height, unsigned char Value = 73)
		{
			const std::vector<std::byte> Pixels(static_cast<std::size_t>(Width) * Height * 3, static_cast<std::byte>(Value));
			return TImageEntry(TBitmapImageView{ Width, Height, TBitmapAlphaMode::Opaque, Pixels, {} });
		}

		void ImageAssetValues()
		{
			const std::array Variants{ VariantSource(64, 32), VariantSource(16, 8), VariantSource(32, 16) };
			const TImageAsset Asset(Variants);
			CHECK(Asset.GetVariantCount() == 3);
			CHECK(Asset.GetVariant(0) == Variants[1]);
			CHECK(Asset.GetVariant(1) == Variants[2]);
			CHECK(Asset.GetVariant(2) == Variants[0]);
			const std::array Ordered{ Variants[1], Variants[2], Variants[0] };
			CHECK(Asset == TImageAsset(Ordered));
			const auto Copy = Asset;
			auto Changed = Ordered;
			Changed[1] = VariantSource(32, 16, 19);
			CHECK(!(Asset == TImageAsset(Changed)));
			CHECK(Copy == Asset);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Asset.GetVariant(3);
				}));
			CHECK(Throws<TImageError>(
				[]
				{
					TImageAsset Empty(std::span<const TImageEntry>{});
				}));
			const std::array Duplicate{ VariantSource(16, 8), VariantSource(16, 8, 19) };
			CHECK(Throws<TImageError>(
				[&]
				{
					TImageAsset Invalid(Duplicate);
				}));
			const std::array Mismatched{ VariantSource(16, 8), VariantSource(16, 16) };
			CHECK(Throws<TImageError>(
				[&]
				{
					TImageAsset Invalid(Mismatched);
				}));
			std::vector<TImageEntry> Sizes;
			for (int I = 17; I; --I)
				Sizes.push_back(VariantSource(I, I));
			const TImageAsset ManySizes(Sizes);
			CHECK(ManySizes.GetVariantCount() == Sizes.size());
			for (std::size_t I = 0; I < Sizes.size(); ++I)
				CHECK(ManySizes.GetVariant(I).GetWidth() == static_cast<int>(I) + 1);

			struct TSelection
			{
				TPixelSize Target;
				int Width;
			};

			for (const auto& Case :
				std::array{ TSelection{ { 16, 8 }, 16 }, TSelection{ { 17, 9 }, 32 }, TSelection{ { 32, 16 }, 32 }, TSelection{ { 33, 17 }, 64 },
					TSelection{ { 65, 33 }, 64 }, TSelection{ { 16, 9 }, 32 }, TSelection{ { 33, 8 }, 64 }, TSelection{ { 1, 1 }, 16 } })
			{
				const auto& Selected = Detail::SelectImageVariant(Asset, Case.Target);
				CHECK(Selected.GetWidth() == Case.Width);
				CHECK(&Selected == &Detail::SelectImageVariant(Copy, Case.Target));
			}
			const TImageAsset Single(Variants[1]);
			CHECK(Single.GetVariantCount() == 1);
			CHECK(Detail::SelectImageVariant(Single, { 4096, 4096 }) == Variants[1]);
			CHECK(Detail::SelectImageVariant(Asset, { 4097, 1 }) == Asset.GetVariant(Asset.GetVariantCount() - 1));
			for (const auto Dpi : { 96u, 120u, 144u, 192u })
			{
				const auto Target = LogicalToPixels(TLogicalSize{ 16, 8 }, TDpi(Dpi));
				CHECK(Detail::SelectImageVariant(Asset, Target).GetWidth() == (Dpi == 96 ? 16 : 32));
			}
			std::printf(
				"IMAGE_ASSET_VALUES canonical_order=1 exact_sources=1 copy_immutable=1 duplicate_refusal=1 aspect_refusal=1 variants=17 selection_exact_cover_largest=1\n");
		}

		void ImageFinalProfileInvariant()
		{
			TUiContext Ui;
			auto Images = MakeComponent<TImageList>(TConstructionContext(Ui));
			const std::array A{ VariantSource(16, 16, 51), VariantSource(32, 32, 52), VariantSource(64, 64, 53) };
			const std::array B{ VariantSource(16, 16, 71), VariantSource(32, 32, 72) };
			const TImageCollection Original(std::array{ TImageAsset(A), TImageAsset(B) });
			Images->SetImages(Original);
			const auto Before = Images->AcquireNativeView(TDpi(96));
			Images->SetSourceSize({ 32, 32 });
			CHECK(Images->GetSourceSize() == (TPixelSize{ 32, 32 }) && Images->GetImages() == Original);
			Images->SetColorDepth(TImageColorDepth::Color16);
			const auto LowDepth = Images->AcquireNativeView(TDpi(96));
			IMAGEINFO Info{};
			BITMAP Bitmap{};
			CHECK(ImageList_GetImageInfo(LowDepth.GetHandle(), 0, &Info) && GetObjectW(Info.hbmImage, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap) &&
				Bitmap.bmBitsPixel == 16);
			CHECK(Images->GetImages() == Original && ImageList_GetImageCount(Before.GetHandle()) == 2);
			bool NamedSlot = false;
			try
			{
				Images->SetSourceSize({ 64, 64 });
			}
			catch (const TImageError& Error)
			{
				NamedSlot = Error.GetCode() == TImageErrorCode::SizeMismatch &&
					std::string_view(Error.what()).find("slot 1") != std::string_view::npos &&
					std::string_view(Error.what()).find("64x64") != std::string_view::npos;
			}
			CHECK(NamedSlot && Images->GetSourceSize() == (TPixelSize{ 32, 32 }) &&
				Images->AcquireNativeView(TDpi(96)).GetHandle() == LowDepth.GetHandle());
			NamedSlot = false;
			try
			{
				Images->AddImage(A[0]);
			}
			catch (const TImageError& Error)
			{
				NamedSlot =
					Error.GetCode() == TImageErrorCode::SizeMismatch && std::string_view(Error.what()).find("slot 2") != std::string_view::npos;
			}
			CHECK(NamedSlot && Images->GetImages() == Original && ImageList_GetImageCount(LowDepth.GetHandle()) == 2);
			TImageListEditValue Value({ 32, 32 }, { 24, 24 }, TImageColorDepth::Color24, Original, { 0, 1 });
			const TImageListEditRequest Locked{ TComponentRef<TImageList>(*Images), Value, false };
			bool ReadOnly = false;
			try
			{
				auto Edit = PrepareImageListEdit(std::span(&Locked, 1));
			}
			catch (const TImageError& Error)
			{
				ReadOnly = Error.GetCode() == TImageErrorCode::ProfileReadOnly;
			}
			CHECK(ReadOnly && Images->GetColorDepth() == TImageColorDepth::Color16 && Images->GetDisplaySize() == (TLogicalSize{ 16, 16 }));
			const TImageListEditRequest Allowed{ TComponentRef<TImageList>(*Images), Value, true };
			auto Edit = PrepareImageListEdit(std::span(&Allowed, 1));
			CHECK(Edit.HasChanges());
			Edit.Apply();
			CHECK(Edit.WasPublished() && Images->GetSourceSize() == Value.SourceSize && Images->GetDisplaySize() == Value.DisplaySize &&
				Images->GetColorDepth() == Value.Depth && Images->GetImages() == Original);
			const TImageListEditRequest Clear{ TComponentRef<TImageList>(*Images),
				{ { 12, 8 }, { 24, 16 }, TImageColorDepth::Color32, {}, { std::nullopt, std::nullopt } }, true };
			auto ClearEdit = PrepareImageListEdit(std::span(&Clear, 1));
			ClearEdit.Apply();
			CHECK(ClearEdit.WasPublished() && Images->GetCount() == 0 && Images->GetSourceSize() == (TPixelSize{ 12, 8 }) &&
				Images->GetDisplaySize() == (TLogicalSize{ 24, 16 }) && ImageList_GetImageCount(Before.GetHandle()) == 2);
			auto Refill = Images->StaticClass().PrepareEdit(*Images,
				std::array{ TPropertyAssignment{ "SourceWidth", std::int64_t{ 16 } }, TPropertyAssignment{ "SourceHeight", std::int64_t{ 16 } },
					TPropertyAssignment{ "DisplayWidth", std::int64_t{ 16 } }, TPropertyAssignment{ "DisplayHeight", std::int64_t{ 16 } },
					TPropertyAssignment{ "ColorDepth", std::int64_t{ 32 } }, TPropertyAssignment{ "Images", Original } });
			Refill.Apply();
			const auto Restored = Images->AcquireNativeView(TDpi(96));
			CHECK(Refill.WasPublished() && Images->GetSourceSize() == (TPixelSize{ 16, 16 }) && Images->GetImages() == Original);
			const TImageListEditRequest WrongAspect{ TComponentRef<TImageList>(*Images),
				{ { 16, 32 }, { 16, 32 }, TImageColorDepth::Color32, Original, { 0, 1 } }, true };
			bool NamedAspect = false;
			try
			{
				auto Refused = PrepareImageListEdit(std::span(&WrongAspect, 1));
			}
			catch (const TImageError& Error)
			{
				NamedAspect = Error.GetCode() == TImageErrorCode::SizeMismatch &&
					std::string_view(Error.what()).find("slot 0") != std::string_view::npos &&
					std::string_view(Error.what()).find("16x32") != std::string_view::npos;
			}
			CHECK(NamedAspect && Images->GetImages() == Original && Images->AcquireNativeView(TDpi(96)).GetHandle() == Restored.GetHandle());
			Detail::TBarTestAccess::Fail(Detail::TBarFault::ImageCreate);
			CHECK(NativeImageRefused(
				[&]
				{
					Images->SetColorDepth(TImageColorDepth::Color24);
				}));
			CHECK(Images->GetColorDepth() == TImageColorDepth::Color32 && Images->GetImages() == Original &&
				Images->AcquireNativeView(TDpi(96)).GetHandle() == Restored.GetHandle());
			const TImageListEditRequest Noop{ TComponentRef<TImageList>(*Images),
				{ { 16, 16 }, { 16, 16 }, TImageColorDepth::Color32, Original, { 0, 1 } }, false };
			auto NoopEdit = PrepareImageListEdit(std::span(&Noop, 1));
			CHECK(!NoopEdit.HasChanges());
			NoopEdit.Apply();
			CHECK(!NoopEdit.WasPublished());
			std::puts(
				"IMAGE_PROFILE_FINAL_INVARIANT populated_nominal=1 first_missing_slot=1 depth_projection=1 prepared_tuple=1 clear_reprofile=1 unchanged_sources=1 read_only_preparation=1 native_failure_strong=1");
		}

		void LargeImageCollections()
		{
			std::vector<TImageEntry> Sources;
			for (int Size = 240; Size <= 256; ++Size)
				Sources.push_back(VariantSource(Size, Size));
			const TImageAsset Large(Sources);
			const std::vector<TImageAsset> Assets(65, Large);
			const TImageCollection Collection(Assets);
			CHECK(Collection.GetCount() == 65 && Collection.GetAsset(64).GetVariantCount() == 17);
			Sources.clear();
			for (const auto& Source : ImageVariantBudgetFixtures::Sources)
			{
				const auto Bytes = std::as_bytes(Source.Png);
				Sources.emplace_back(TPngImageView{ Source.Size, Source.Size, Bytes });
			}
			const TImageAsset Compressed(Sources);
			const std::vector<TImageAsset> Decoded(17, Compressed);
			CHECK(TImageCollection(Decoded).GetCount() == Decoded.size());
			const auto Transparent = Detail::TImageTestAccess::Project(Compressed.GetVariant(15), { 1, 1 }, TImageColorDepth::Color32);
			CHECK(Transparent.Pixels == std::vector<std::byte>(4));
		}

		std::vector<std::byte> ImageBytes(std::span<const unsigned char> Values)
		{
			std::vector<std::byte> Result;
			for (const auto V : Values)
				Result.push_back(static_cast<std::byte>(V));
			return Result;
		}

		void ImageFilterOracle()
		{
			for (const auto& Case : ImageScalingOracle::Cases)
			{
				const auto Pixels = ImageBytes(Case.Pixels);
				const auto Actual = Detail::ScaleImagePixels(Pixels, Case.Source, Case.Target);
				const auto Expected = ImageBytes(Case.Expected);
				if (Actual != Expected)
					std::printf("IMAGE_FILTER_MISMATCH case=%s\n", Case.Name);
				CHECK(Actual == Expected);
				CHECK(Pixels == ImageBytes(Case.Pixels));
			}
			const std::array<unsigned char, 8> Half{ 0, 0, 0, 0, 1, 3, 5, 255 };
			CHECK((Detail::ScaleImagePixels(ImageBytes(Half), { 2, 1 }, { 1, 1 }) == ImageBytes(std::array<unsigned char, 4>{ 1, 2, 3, 128 })));
			// A separable implementation that rounds its horizontal values first
			// produces a different answer for several fractional-alpha oracle cases.
			std::printf("IMAGE_FILTER_ORACLE rational_cases=10 ties_up=1 exact_bypass=1 mixed_axes=1 single_rounding=1\n");
		}

		void ImageAreaCoverage()
		{
			std::vector<std::byte> Checker(256 * 256 * 4), Glyph(Checker.size());
			for (unsigned Y = 0; Y < 256; ++Y)
				for (unsigned X = 0; X < 256; ++X)
				{
					const auto I = (Y * 256 + X) * 4;
					for (unsigned C = 0; C < 3; ++C)
					{
						Checker[I + C] = static_cast<std::byte>((X + Y) % 2 ? 255 : 0);
						Glyph[I + C] = static_cast<std::byte>(X % 16 == 0 ? 255 : 0);
					}
					Checker[I + 3] = Glyph[I + 3] = std::byte{ 255 };
				}
			const auto Average = Detail::ScaleImagePixels(Checker, { 256, 256 }, { 16, 16 });
			const auto FineGlyph = Detail::ScaleImagePixels(Glyph, { 256, 256 }, { 16, 16 });
			for (unsigned I = 0; I < 16 * 16; ++I)
			{
				for (unsigned C = 0; C < 3; ++C)
				{
					CHECK(Average[I * 4 + C] == std::byte{ 128 });
					CHECK(FineGlyph[I * 4 + C] == std::byte{ 16 });
				}
				CHECK(Average[I * 4 + 3] == std::byte{ 255 });
				CHECK(FineGlyph[I * 4 + 3] == std::byte{ 255 });
			}
			const auto One = ImageBytes(std::array<unsigned char, 4>{ 7, 13, 19, 23 });
			const auto Wide = Detail::ScaleImagePixels(One, { 1, 1 }, { 4096, 1 });
			CHECK(Wide.size() == 4096 * 4);
			for (std::size_t I = 0; I < Wide.size(); ++I)
				CHECK(Wide[I] == One[I % 4]);
			CHECK(Detail::ScaleImagePixels(One, { 1, 1 }, { 4097, 1 }).size() == 4097 * 4);
			CHECK(Throws<TImageError>(
				[&]
				{
					Detail::ScaleImagePixels(One, { 1, 1 }, { 0, 1 });
				}));
			CHECK(Throws<TImageError>(
				[&]
				{
					Detail::ScaleImagePixels(One, { 2, 1 }, { 1, 1 });
				}));
			std::printf("IMAGE_AREA_COVERAGE source_256_target_16=1 checkerboard=1 fine_glyph=1 extended_axis=4097 typed_limits=1\n");
		}

		void ImageSourceNormalization()
		{
			const std::array<std::byte, 8> Straight{ std::byte{ 255 }, std::byte{ 0 }, std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 },
				std::byte{ 0 }, std::byte{ 255 }, std::byte{ 0 } };
			const TImageEntry Entry(TBitmapImageView{ 2, 1, TBitmapAlphaMode::Straight, Straight, {} });
			const auto Scaled = Detail::TImageTestAccess::Project(Entry, { 1, 1 }, TImageColorDepth::Color32);
			CHECK(Scaled.Depth == 32);
			CHECK(Scaled.Size.Width == 1 && Scaled.Size.Height == 1);
			// Transparent red cannot bleed into the surviving blue pixel.
			CHECK(Scaled.Pixels == ImageBytes(std::array<unsigned char, 4>{ 254, 0, 0, 128 }));
			CHECK(std::get<TBitmapImageView>(Entry.GetSource()).Pixels[0] == std::byte{ 255 });
			CHECK(std::get<TBitmapImageView>(Entry.GetSource()).Pixels[6] == std::byte{ 255 });
			const std::array<std::byte, 3> White{ std::byte{ 255 }, std::byte{ 255 }, std::byte{ 255 } };
			const std::array<std::byte, 1> And{ std::byte{ 128 } }, Xor{ std::byte{ 128 } };
			const TImageEntry Monochrome(TMonochromeIconView{ 1, 1, And, Xor });
			const TImageEntry Color(TColorIconView{ 1, 1, TImagePixelFormat::Bgr24, White, And });
			for (const auto* Image : { &Monochrome, &Color })
			{
				const auto Transparent = Detail::TImageTestAccess::Project(*Image, { 2, 2 }, TImageColorDepth::Color32);
				for (const auto Byte : Transparent.Pixels)
					CHECK(Byte == std::byte{ 0 });
			}
			CHECK(Monochrome.GetDestinationDependentPixelCount() == 1);
			CHECK(Color.GetDestinationDependentPixelCount() == 1);
			const std::array<std::byte, 8> LowAlpha{ std::byte{ 63 }, std::byte{ 31 }, std::byte{ 15 }, std::byte{ 127 }, std::byte{ 63 },
				std::byte{ 31 }, std::byte{ 15 }, std::byte{ 127 } };
			const TImageEntry Premultiplied(TBitmapImageView{ 2, 1, TBitmapAlphaMode::Premultiplied, LowAlpha, {} });
			const auto Premult = Detail::TImageTestAccess::Project(Premultiplied, { 1, 1 }, TImageColorDepth::Color32);
			CHECK(Premult.Pixels == ImageBytes(std::array<unsigned char, 4>{ 126, 62, 30, 127 }));
			for (const auto Depth : { TImageColorDepth::Color16, TImageColorDepth::Color24 })
			{
				const auto Masked = Detail::TImageTestAccess::Project(Premultiplied, { 1, 1 }, Depth);
				CHECK(Masked.Depth == 24);
				CHECK(Masked.Pixels == std::vector<std::byte>(3));
				const auto Unmasked = Detail::TImageTestAccess::Project(Entry, { 1, 1 }, Depth);
				CHECK(Unmasked.Pixels == ImageBytes(std::array<unsigned char, 3>{ 254, 0, 0 }));
			}
			const auto Png = std::span(reinterpret_cast<const std::byte*>(PngFixtures::Transparent.data()), PngFixtures::Transparent.size());
			const TImageEntry TransparentPng(TPngImageView{ 16, 16, Png });
			const TImageAsset PngAsset(TransparentPng);
			const auto PngPixels = Detail::TImageTestAccess::Project(TransparentPng, { 7, 5 }, TImageColorDepth::Color32);
			for (const auto Byte : PngPixels.Pixels)
				CHECK(Byte == std::byte{ 0 });
			const auto Stored = std::get<TPngImageView>(PngAsset.GetVariant(0).GetSource()).Png;
			CHECK(std::equal(Png.begin(), Png.end(), Stored.begin(), Stored.end()));
			std::printf(
				"IMAGE_SOURCE_SCALING premultiplied=1 masks_before_filter=1 xor_transparent=1 png=1 canonical_sources_preserved=1 post_filter_128_threshold=1\n");
		}

		void ImageNativeViews()
		{
			std::optional<TNativeImageView> Retained;
			{
				TUiContext Ui;
				auto Images = MakeComponent<TImageList>(TConstructionContext(Ui));
				Images->SetImages(TImageCollection(std::array{ TImageAsset(VariantSource(16, 16)) }));
				const auto Original = Images->GetImages();
				const auto View = Images->AcquireNativeView(TDpi(96));
				const auto Same = Images->AcquireNativeView(TDpi(96));
				const auto View144 = Images->AcquireNativeView(TDpi(144));
				const auto View192 = Images->AcquireNativeView(TDpi(192));
				CHECK(View.GetHandle() == Same.GetHandle() && View.GetDpi() == TDpi(96));
				CHECK(View.GetPixelSize() == (TPixelSize{ 16, 16 }) && View144.GetPixelSize() == (TPixelSize{ 24, 24 }) &&
					View192.GetPixelSize() == (TPixelSize{ 32, 32 }));
				CHECK(View.GetHandle() != View144.GetHandle() && View144.GetHandle() != View192.GetHandle());
				for (const auto* V : std::array{ &View, &View144, &View192 })
				{
					const auto Info = Detail::TImageTestAccess::Describe(*V, 0);
					CHECK(Info.SourcePixels == (TPixelSize{ 16, 16 }) && Info.TargetPixels == V->GetPixelSize() &&
						Info.SourceKind == TImageKind::Bitmap && Info.Resampled() == (V->GetDpi() != TDpi(96)) && !Info.DestinationDependentPixels);
				}
				Images->SetDisplaySize({ 24, 24 });
				const auto Changed = Images->AcquireNativeView(TDpi(96));
				CHECK(Changed.GetPixelSize() == (TPixelSize{ 24, 24 }) && Changed.GetHandle() == View144.GetHandle());
				CHECK(View.GetPixelSize() == (TPixelSize{ 16, 16 }) && ImageList_GetImageCount(View.GetHandle()) == 1);
				CHECK(Images->GetImages() == Original && Images->GetSourceSize() == (TPixelSize{ 16, 16 }));
				bool ThreadRefused = false;
				std::thread Foreign(
					[&]
					{
						ThreadRefused = Throws<std::logic_error>(
							[&]
							{
								View.GetHandle();
							});
					});
				Foreign.join();
				CHECK(ThreadRefused);
				Retained.emplace(View192);
				auto Source32 = MakeComponent<TImageList>(TConstructionContext(Ui), TPixelSize{ 32, 32 });
				Source32->SetImages(TImageCollection(std::array{ TImageAsset(VariantSource(32, 32)) }));
				CHECK(Source32->GetDisplaySize() == (TLogicalSize{ 16, 16 }) &&
					Source32->AcquireNativeView(TDpi(96)).GetPixelSize() == (TPixelSize{ 16, 16 }));
				auto Empty = MakeComponent<TImageList>(TConstructionContext(Ui));
				const auto EmptyView = Empty->AcquireNativeView(TDpi(96));
				CHECK(EmptyView.GetHandle() && ImageList_GetImageCount(EmptyView.GetHandle()) == 0);
				Empty->SetDisplaySize({ 256, 256 });
				const auto HighDpi = Empty->AcquireNativeView(TDpi(768));
				CHECK((HighDpi.GetPixelSize() == TPixelSize{ 2048, 2048 } && ImageList_GetImageCount(HighDpi.GetHandle()) == 0));
				CHECK(ImageList_GetImageCount(EmptyView.GetHandle()) == 0 && EmptyView.GetPixelSize() == (TPixelSize{ 16, 16 }));
			}
			CHECK(Retained && Retained->GetPixelSize() == (TPixelSize{ 32, 32 }) && ImageList_GetImageCount(Retained->GetHandle()) == 1);
			Retained.reset();
			std::printf("IMAGE_NATIVE_VIEWS dpi=96,144,192 immutable=1 source_context_retired=1 creator_thread=1 empty_measured_refusal=1\n");
		}

		class TImagePresentationProbe final : public TButton
		{
		public:
			using TButton::TButton;
			unsigned ImagesChanged = 0;
			TPresentationChangeFlags LastFlags = TPresentationChangeFlags::None;
			std::function<void()> OnImage;

		protected:
			void PresentationChanged(const TPresentationChange& Change) override
			{
				if ((Change.Flags & TPresentationChangeFlags::Images) != TPresentationChangeFlags::None)
				{
					++ImagesChanged;
					LastFlags = Change.Flags;
					if (OnImage)
						OnImage();
				}
			}
		};

		void MenuAndPageImages()
		{
			TUiContext Ui;
			TApplication App(Ui);
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Name = "ImageForm";
			auto& Images = Root->Create<TImageList>();
			Images.Name = "Icons";
			Images.SetImages(TImageCollection(std::array{ TImageAsset(VariantSource(16, 16, 42)), TImageAsset(VariantSource(16, 16, 157)) }));
			const TComponentRef<TImageList> Source(Images);
			auto& Menu = Root->Create<TMainMenu>();
			Menu.Name = "Commands";
			Menu.Images = Source;
			auto& Heading = Menu.AddItem(TMenuItemKind::Submenu);
			Heading.Name = "FileMenu";
			Heading.Caption = L"File";
			Heading.ImageIndex = 0;
			auto& Command = Heading.AddItem(TMenuItemKind::Command);
			Command.Name = "NewFile";
			Command.Caption = L"New";
			Command.ImageIndex = 1;
			auto& Popup = Root->Create<TContextMenu>();
			Popup.Name = "Context";
			Popup.Images = Source;
			auto& Choice = Popup.AddItem(TMenuItemKind::Command);
			Choice.Name = "Open";
			Choice.Caption = L"Open";
			Choice.ImageIndex = 0;
			Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
			Root->SetContextMenu(TComponentRef<TContextMenu>(Popup));
			auto& Pages = Root->Create<TPageControl>();
			Pages.Name = "Pages";
			Pages.Parent = Root.get();
			Pages.Images = Source;
			auto& Sheet = Pages.AddPage(L"Home");
			Sheet.Name = "Home";
			Sheet.ImageIndex = 1;
			const auto Document = CaptureForm(*Root).GetDocument();
			const auto Text = WriteForm(Document, GetBuiltinFormComponents()->GetCatalog());
			auto Copy = LoadForm(Ui, Text);
			CHECK(CaptureForm(Copy).GetDocument() == Document);
			RealizeHost(*Root, TDesktopPolicy::Hidden);
			const auto Pixels = [](HMENU Menu, UINT Position)
			{
				MENUITEMINFOW Info{ sizeof(Info) };
				Info.fMask = MIIM_BITMAP;
				CHECK(GetMenuItemInfoW(Menu, Position, TRUE, &Info));
				DIBSECTION Bitmap{};
				CHECK(GetObjectW(Info.hbmpItem, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
				return static_cast<const DWORD*>(Bitmap.dsBm.bmBits)[Bitmap.dsBm.bmWidth + 1];
			};
			for (auto Mode : { TColorMode::Light, TColorMode::Dark })
			{
				App.SetColorMode(Mode);
				const auto GetSheetIndex = [&]
				{
					TCITEMW Item{};
					Item.mask = TCIF_IMAGE;
					CHECK(TabCtrl_GetItem(Pages.GetHandle(), 0, &Item));
					return Item.iImage;
				};
				CHECK(GetSheetIndex() == 1);
				CHECK(TabCtrl_GetImageList(Pages.GetHandle()) == Images.AcquireNativeView(*Pages.GetWindowDpi()).GetHandle());
				const auto Original = Pixels(GetSubMenu(Menu.GetHandle(), 0), 0);
				CHECK(Original != Pixels(Menu.GetHandle(), 0));
				Images.ReplaceAsset(1, TImageAsset(VariantSource(16, 16, Mode == TColorMode::Light ? 73 : 112)));
				CHECK(Pixels(GetSubMenu(Menu.GetHandle(), 0), 0) != Original);
				CHECK(TabCtrl_GetImageList(Pages.GetHandle()) == Images.AcquireNativeView(*Pages.GetWindowDpi()).GetHandle());
				Sheet.ImageIndex = -1;
				CHECK(GetSheetIndex() == -1);
				Sheet.ImageIndex = 1;
			}
			App.SetColorMode(TColorMode::Light);
		}

		void ImageConsumerCohort()
		{
			TUiContext Ui;
			TApplication App(Ui);
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Visible = false;
			Root->SetGeometry(TFormGeometry{ { 0, 0 }, { 600, 400 } });
			auto& Images = Root->Create<TImageList>();
			Images.SetImages(TImageCollection(std::array{ TImageAsset(VariantSource(16, 16, 73)), TImageAsset(VariantSource(16, 16, 149)) }));
			const auto Original = Images.GetImages();
			auto& Actions = Root->Create<TActionList>();
			Actions.SetImages(TComponentRef<TImageList>(Images));
			auto& Action = Actions.Add();
			Action.SetCaption(L"Image action");
			Action.SetImageIndex(1);
			Root->SetActionList(TComponentRef<TActionList>(Actions));
			auto& Tools = Root->Create<TToolBar>();
			Tools.Parent = Root.get();
			Tools.SetImages(TComponentRef<TImageList>(Images));
			Tools.AddItem(TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(Action));
			auto& Button = Root->Create<TImagePresentationProbe>();
			Button.Parent = Root.get();
			Button.SetAction(TComponentRef<TAction>(Action));
			auto& Tree = Root->Create<TTreeView>();
			Tree.Parent = Root.get();
			Tree.SetImages(TComponentRef<TImageList>(Images));
			auto& List = Root->Create<TListView>();
			List.Parent = Root.get();
			List.SetSmallImages(TComponentRef<TImageList>(Images));
			List.SetLargeImages(TComponentRef<TImageList>(Images));
			auto& Combo = Root->Create<TComboBoxEx>();
			Combo.Parent = Root.get();
			Combo.SetImages(TComponentRef<TImageList>(Images));
			std::vector<TComboExItem> Choices(48, TComboExItem{ L"Choice", 1 });
			Combo.SetItems(TComboExItems(Choices));
			Combo.SetItemIndex(1);
			auto& Tabs = Root->Create<TTabControl>();
			Tabs.Parent = Root.get();
			Tabs.SetImages(TComponentRef<TImageList>(Images));
			Tabs.SetTabs(TStringList(std::array<std::wstring_view, 2>{ L"First", L"Last" }));
			Tabs.SetTabIndex(1);
			auto& Menu = Root->Create<TMainMenu>();
			auto& File = Menu.AddItem(TMenuItemKind::Submenu);
			File.Caption = L"Images";
			File.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
			Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
			RealizeHost(*Root, TDesktopPolicy::Hidden);
			const std::array Windows{ Root->GetHandle(), Tools.GetHandle(), Button.GetHandle(), Tree.GetHandle(), List.GetHandle() };
			const auto Field = reinterpret_cast<HWND>(NativeSendMessage(Combo.GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0));
			CHECK(NativeSendMessage(Field, CB_SETTOPINDEX, 7, 0) == CB_OKAY);
			const auto Verify = [&]
			{
				CHECK(NativeSendMessage(Field, CB_GETTOPINDEX, 0, 0) == 7);
				const auto Dpi = *Root->GetWindowDpi();
				const auto Full = Images.AcquireNativeView(Dpi);
				CHECK(Full.GetPixelSize() == LogicalToPixels(Images.GetDisplaySize(), Dpi));
				CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Tools.GetHandle(), TB_GETIMAGELIST, 0, 0)) == Full.GetHandle());
				CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Tree.GetHandle(), TVM_GETIMAGELIST, TVSIL_NORMAL, 0)) == Full.GetHandle());
				CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(List.GetHandle(), LVM_GETIMAGELIST, LVSIL_SMALL, 0)) == Full.GetHandle());
				CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(List.GetHandle(), LVM_GETIMAGELIST, LVSIL_NORMAL, 0)) == Full.GetHandle());
				CHECK(TabCtrl_GetImageList(Tabs.GetHandle()) == Full.GetHandle() && TabCtrl_GetCurSel(Tabs.GetHandle()) == 1);
				CHECK(reinterpret_cast<HIMAGELIST>(NativeSendMessage(Combo.GetHandle(), CBEM_GETIMAGELIST, 0, 0)) == Full.GetHandle());
				CHECK(NativeSendMessage(Combo.GetHandle(), CB_GETCURSEL, 0, 0) == 1);
				BUTTON_IMAGELIST Single{};
				CHECK(NativeSendMessage(Button.GetHandle(), BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&Single)) != 0);
				int Width = 0, Height = 0;
				CHECK(Single.himl != Full.GetHandle() && ImageList_GetImageCount(Single.himl) == 1 &&
					ImageList_GetIconSize(Single.himl, &Width, &Height) && (TPixelSize{ Width, Height }) == Full.GetPixelSize());
				MENUITEMINFOW Item{ sizeof(Item) };
				Item.fMask = MIIM_BITMAP;
				CHECK(GetMenuItemInfoW(GetSubMenu(Menu.GetHandle(), 0), 0, TRUE, &Item));
				BITMAP Bitmap{};
				CHECK(GetObjectW(Item.hbmpItem, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
				CHECK((TPixelSize{ Bitmap.bmWidth, Bitmap.bmHeight }) == Full.GetPixelSize());
				CHECK(Images.GetImages() == Original && Action.GetImageIndex() == 1 && !App.GetLastException());
				CHECK((Windows == std::array{ Root->GetHandle(), Tools.GetHandle(), Button.GetHandle(), Tree.GetHandle(), List.GetHandle() }));
			};
			Button.OnImage = [&]
			{
				Verify();
				CHECK(!Root->GetLayoutPending());
			};
			Verify();
			for (const auto Display : { TLogicalSize{ 16, 16 }, TLogicalSize{ 24, 24 } })
			{
				Images.SetDisplaySize(Display);
				Verify();
				Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(*Root);
				MSG Completion{};
				const auto Id = Detail::TFormTestAccess::DpiCompletionMessageId();
				CHECK(PeekMessageW(&Completion, Root->GetHandle(), Id, Id, PM_REMOVE));
				DispatchMessageW(&Completion);
				Verify();
				CHECK(!Detail::TFormTestAccess::PresentationSession(*Root).LayoutHolds);
			}
			CHECK(Button.ImagesChanged == 1 && Button.LastFlags == TPresentationChangeFlags::Images);
			Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(*Root);
			Images.SetDisplaySize({ 32, 32 });
			CHECK(Button.ImagesChanged == 1);
			MSG Combined{};
			const auto CompletionId = Detail::TFormTestAccess::DpiCompletionMessageId();
			CHECK(PeekMessageW(&Combined, Root->GetHandle(), CompletionId, CompletionId, PM_REMOVE));
			DispatchMessageW(&Combined);
			Verify();
			CHECK(Button.ImagesChanged == 2 && Button.LastFlags == (TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Images));
			Button.OnImage = [&]
			{
				Verify();
				CHECK(!Root->GetLayoutPending());
				if (Button.ImagesChanged == 3)
					Images.SetDisplaySize({ 48, 48 });
			};
			Images.SetDisplaySize({ 24, 24 });
			Verify();
			CHECK(Button.ImagesChanged == 4 && Images.GetDisplaySize() == (TLogicalSize{ 48, 48 }));
			Button.OnImage = {};
			for (const auto Depth : { TImageColorDepth::Color16, TImageColorDepth::Color24, TImageColorDepth::Color32 })
			{
				const auto Old = Images.AcquireNativeView(*Root->GetWindowDpi());
				Images.SetColorDepth(Depth);
				Verify();
				const auto Current = Images.AcquireNativeView(*Root->GetWindowDpi());
				IMAGEINFO Info{};
				BITMAP Bitmap{};
				CHECK(ImageList_GetImageInfo(Current.GetHandle(), 0, &Info) && GetObjectW(Info.hbmImage, sizeof(Bitmap), &Bitmap) == sizeof(Bitmap));
				CHECK(Bitmap.bmBitsPixel ==
						(Depth == TImageColorDepth::Color16          ? 16
								: Depth == TImageColorDepth::Color24 ? 24
																	 : 32) &&
					ImageList_GetImageCount(Old.GetHandle()) == 2 && Images.GetImages() == Original);
			}
			std::puts(
				"IMAGE_DEPTH_PRESENTATION populated=1 projection_only=1 toolbar_button_tree_list_menu=1 sources_preserved=1 old_views_retained=1");
			std::printf("IMAGE_CONSUMER_COHORT actual_dpi=%u toolbar=1 button_slot=1 tree=1 list_roles=2 menu=1 display_reproject=1 stable_hwnds=1\n",
				Root->GetWindowDpi()->Value);
			std::printf("IMAGE_PRESENTATION_NOTIFICATIONS settled=1 dpi_coalesced=1 reentrant_latest_generation=1\n");
		}

		void ImageSourceWriteDependencies()
		{
			TUiContext Ui;
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			auto OtherRoot = MakeComponent<TForm>(TConstructionContext(Ui));
			auto& Images = Root->Create<TImageList>();
			auto& Other = OtherRoot->Create<TImageList>();
			const TImageCollection Original(std::array{ TImageAsset(VariantSource(16, 16, 41)) });
			const TImageCollection Next(std::array{ TImageAsset(VariantSource(16, 16, 83)) });
			Images.SetImages(Original);
			Other.SetImages(Original);
			auto& Actions = Root->Create<TActionList>();
			Actions.SetImages(TComponentRef<TImageList>(Images));
			auto& Action = Actions.Add();
			Action.SetImageIndex(0);
			Root->SetActionList(TComponentRef<TActionList>(Actions));
			auto& Bar = Root->Create<TToolBar>();
			Bar.Parent = Root.get();
			auto& Button = Root->Create<TButton>();
			Button.Parent = Root.get();
			auto& Unrelated = OtherRoot->Create<TToolBar>();
			Unrelated.Parent = OtherRoot.get();
			const auto Prepare = [&]
			{
				return Images.StaticClass().PrepareEdit(Images, std::array{ TPropertyAssignment{ "Images", Next } });
			};
			const auto Refused = [&](auto& Pending, const char* Case)
			{
				bool Stale = false;
				try
				{
					Pending.Apply();
				}
				catch (const std::logic_error&)
				{
					Stale = true;
				}
				if (!Stale || Pending.WasPublished() || Images.GetImages() != Original)
					std::printf("IMAGE_SOURCE_DEPENDENCY case=%s stale=%u published=%u unchanged=%u\n", Case, Stale ? 1u : 0u,
						Pending.WasPublished() ? 1u : 0u, Images.GetImages() == Original ? 1u : 0u);
				CHECK(Stale && !Pending.WasPublished() && Images.GetImages() == Original);
			};
			{
				auto Pending = Prepare();
				Bar.SetImages(TComponentRef<TImageList>(Images));
				Refused(Pending, "new-toolbar-binding");
			}
			{
				auto Pending = Prepare();
				Button.SetAction(TComponentRef<TAction>(Action));
				Refused(Pending, "new-button-binding");
			}
			for (const bool Back : { false, true })
			{
				auto Pending = Prepare();
				Bar.SetImages(TComponentRef<TImageList>(Other));
				if (Back)
					Bar.SetImages(TComponentRef<TImageList>(Images));
				Refused(Pending, Back ? "toolbar-away-back" : "toolbar-away");
				if (!Back)
					Bar.SetImages(TComponentRef<TImageList>(Images));
			}
			for (const bool Back : { false, true })
			{
				auto Pending = Prepare();
				Button.SetAction({});
				if (Back)
					Button.SetAction(TComponentRef<TAction>(Action));
				Refused(Pending, Back ? "button-away-back" : "button-away");
				if (!Back)
					Button.SetAction(TComponentRef<TAction>(Action));
			}
			{
				auto Pending = Prepare();
				Unrelated.SetShowCaptions(true);
				Pending.Apply();
				CHECK(Pending.WasPublished() && Images.GetImages() == Next);
			}
			{
				auto Pending = Images.StaticClass().PrepareEdit(Images, std::array{ TPropertyAssignment{ "Images", Original } });
				auto& Added = OtherRoot->Create<TToolBar>();
				Added.Parent = OtherRoot.get();
				Pending.Apply();
				CHECK(Pending.WasPublished() && Images.GetImages() == Original);
			}
			CHECK(!Root->HandleAllocated() && !OtherRoot->HandleAllocated() && !Bar.HandleAllocated() && !Button.HandleAllocated());
			std::puts(
				"IMAGE_SOURCE_DEPENDENCIES new_toolbar_binding=stale new_button_binding=stale away=stale away_back=stale unrelated_change=valid unrelated_registration=valid hidden=1");
		}

#include "image_membership_tests.inc"

	}

	int ImageVariants()
	{
		Run("immutable canonical image assets and variant selection", ImageAssetValues);
		Run("image file source import", ImageFileImport);
		Run("large multi-resolution image collections", LargeImageCollections);
		Run("image projection reservations retain every live generation", ImageProjectionReservations);
		Run("exact rational image scaling oracle", ImageFilterOracle);
		Run("area coverage retains fine source features", ImageAreaCoverage);
		Run("source normalization and native boundary", ImageSourceNormalization);
		Run("owning per-DPI native image generations", ImageNativeViews);
		Run("final image profile invariant and prepared policy", ImageFinalProfileInvariant);
		Run("menu and page images follow the bound image list", MenuAndPageImages);
		Run("image consumers share the current-DPI root cohort", ImageConsumerCohort);
		Run("ordinary image writes track only their real consumers", ImageSourceWriteDependencies);
		Run("image membership transactions retain unique live clients", ImageMembershipTransactions);

		return Failures == 0 ? 0 : 1;
	}
} // namespace DclTests::Geometry
